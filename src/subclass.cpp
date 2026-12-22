// M6b: hero subclasses, ported (simplified) from Shattered Pixel Dungeon's HeroSubClass:
//   warrior: Berserker (Berserk buff) / Gladiator (Combo buff)
//   mage:    Battlemage / Warlock (SoulMark)
//   rogue:   Assassin (Preparation) / Freerunner (Momentum)
//   huntress:Sniper / Warden
// Offered once, when Tengu dies (the Tengu's mask / Tome of Mastery of the original).
#include "gameview.h"
#include "terrain.h"
#include "rng.h"
#include "audio.h"

#include <QtCore/QString>

static const int HERO_ATK[] = { 13, 14, 15, 0 };
static const Anim heroAttackAnim = { HERO_ATK, 4, 15.0f, false };

enum { SUB_NONE, SUB_BERSERKER, SUB_GLADIATOR, SUB_BATTLEMAGE, SUB_WARLOCK, SUB_ASSASSIN, SUB_FREERUNNER,
       SUB_SNIPER, SUB_WARDEN };

static int cheb(int a, int b)
{
    return qMax(qAbs(a % Level::WIDTH - b % Level::WIDTH), qAbs(a / Level::WIDTH - b / Level::WIDTH));
}

void GameView::resetSub()
{
    subClass = 0; subOffer = false; warmK = 0;
    comboN = 0; comboT = 0.0f; comboClobber = comboParry = false; parryArmed = false;
    ragePower = 0.0f; rageState = 0; rageShield = 0; rageBuf = 0; rageRecover = 0;
    momStacks = 0; freerunT = 0; freerunCD = 0; movedFlag = false;
    prepT = 0; prepAttacked = false; bmHits = 0; barkT = 0; subAcc = 0.0f;
}

void GameView::setSubclass(int s)
{
    resetSub();
    subClass = s;
    showMessage(QString::fromUtf8("คุณกลายเป็น %1!").arg(subNameOf(s)));
    playSound(SND_MASTERY);
    fovDirty = true;
}

// the button on the HUD, if this subclass has an action
bool GameView::hasSubButton() const
{
    return subClass == SUB_BERSERKER || subClass == SUB_GLADIATOR || subClass == SUB_FREERUNNER;
}

// ------------------------------------------------------------------ the hero hits

// Berserker: rage makes blows stronger; Assassin: a hidden hero strikes harder and can finish.
int GameView::subMeleeDamage(Mob& m, int dmg, bool helpless)
{
    if (subClass == SUB_BERSERKER) {
        float f = 1.0f + ragePower / 2.0f;                // Berserk.damageFactor
        if (f > 1.5f) f = 1.5f;
        dmg = (int)(dmg * f + 0.5f);
    } else if (subClass == SUB_ASSASSIN && (helpless || invisT > 0)) {
        static const float BONUS[5] = { 0.0f, 0.10f, 0.20f, 0.35f, 0.50f };
        static const float KO[5]    = { 0.0f, 0.03f, 0.10f, 0.20f, 0.50f };
        static const int ROLLS[5]   = { 1, 1, 1, 2, 3 };
        int lvl = prepT >= 9 ? 4 : prepT >= 5 ? 3 : prepT >= 3 ? 2 : 1;       // Preparation.AttackLevel
        for (int i = 1; i < ROLLS[lvl]; i++) {
            int d2 = heroDamageRoll();
            if (d2 > dmg) dmg = d2;
        }
        dmg = (int)(dmg * (1.0f + BONUS[lvl]) + 0.5f);
        if (!(mobInfo(m.type).flags & MF_BOSS) && m.HP <= (int)(m.HT * KO[lvl] + 0.999f)) {
            dmg = m.HP;
            addFloat(m.pos, QString::fromUtf8("ลอบสังหาร!"), QColor(220, 60, 200));
        }
    }
    return dmg;
}

// called after a melee blow; mid = the monster hit
void GameView::subAfterHit(int mid, int dealt)
{
    prepAttacked = true;
    if (subClass == SUB_GLADIATOR) {
        Mob* m = mobById(mid);
        comboN++;
        comboT = 5.0f;
        if (m && !m->alive) comboT = 15.0f;               // a kill keeps the combo alive longer
        if (comboN >= 2)
            addFloat(hero.cell(), QString::fromUtf8("คอมโบ %1").arg(comboN), QColor(255, 220, 90));
    } else if (subClass == SUB_BATTLEMAGE) {
        bmHits++;
        Mob* m = mobById(mid);
        if (m && m->alive) {                              // the wand's magic rides on the blow
            int ex = Random::IntRange(1, 3 + heroLvl / 3);
            addZap(hero.cell(), m->pos, QColor(120, 200, 255));
            damageMob(*m, ex);
        }
        if (bmHits % 3 == 0 && wandCharges < 3) {
            wandCharges++;
            addFloat(hero.cell(), QString::fromUtf8("ไม้เวทชาร์จ"), QColor(140, 210, 255));
        }
    }
    if (subClass == SUB_WARLOCK && dealt > 0) {
        Mob* m = mobById(mid);
        if (m && m->soulT > 0) subSoulHeal(dealt);
    }
}

void GameView::subSoulHeal(int dealt)
{
    int h = (dealt + 2) / 3;
    if (h > 0 && heroHP < heroHT) {
        heroHP = qMin(heroHT, heroHP + h);
        addFloat(hero.cell(), QString("+%1").arg(h), QColor(180, 90, 230));
    }
}

// Warlock: wand hits may put a soul mark on the target (Wand.wandProc)
void GameView::subWandHit(int mid)
{
    if (subClass != SUB_WARLOCK)
        return;
    Mob* m = mobById(mid);
    if (!m || !m->alive)
        return;
    float lvl = 1.0f + heroLvl / 4;
    float p = 1.0f;
    for (int i = 0; i < (int)lvl + 1; i++) p *= 0.92f;
    if (Random::Float() > p - 0.07f) {
        m->soulT = 10 + (int)lvl;
        addFloat(m->pos, QString::fromUtf8("ตราวิญญาณ"), QColor(190, 100, 240));
    }
}

// ------------------------------------------------------------------ damage taken

int GameView::subDamageHero(int dmg)
{
    if (subClass != SUB_BERSERKER || dmg <= 0)
        return dmg;
    if (rageState == 1 && rageShield > 0) {               // berserking: the shield soaks the blow
        int a = qMin(dmg, rageShield);
        rageShield -= a;
        dmg -= a;
    }
    if (rageState == 0) {                                 // Berserk.damage
        ragePower += (dmg / (float)heroHT) / 3.0f;
        if (ragePower > 1.0f) ragePower = 1.0f;
        rageBuf = 3;
        if (ragePower >= 1.0f)
            showMessage(QString::fromUtf8("โกรธเต็มที่! กดปุ่ม \"คลั่ง\""));
    }
    return dmg;
}

// Gladiator's parry: the next blow is turned aside and answered
bool GameView::subParry(Mob& m)
{
    if (!parryArmed)
        return false;
    parryArmed = false;
    comboT = 5.0f;
    addFloat(hero.cell(), QString::fromUtf8("ปัด!"), QColor(255, 255, 140));
    int mid = m.id;
    int dmg = heroDamageRoll() - Random::IntRange(0, mobInfo(m.type).dr);
    if (dmg < 0) dmg = 0;
    damageMob(m, dmg);
    playSound(SND_HIT);
    Q_UNUSED(mid);
    return true;
}

// ------------------------------------------------------------------ steps and turns

float GameView::subStepTime() const
{
    return freerunT > 0 ? 0.5f : 1.0f;
}

void GameView::subStep(int cell)
{
    movedFlag = true;
    if (subClass == SUB_FREERUNNER && freerunT <= 0 && freerunCD <= 0 && momStacks < 10)
        momStacks++;
    if (subClass == SUB_WARDEN && level->map[cell] == Terrain::HIGH_GRASS)
        barkT = 12;                                       // trampling the grass: barkskin
}

int GameView::subDefBonus() const
{
    return freerunT > 0 ? heroLvl / 2 : 0;
}

int GameView::subDRBonus() const
{
    return barkT > 0 ? 2 + heroLvl / 4 : 0;
}

// one call per hero action; time is the game time that passed
void GameView::subTurn(float time)
{
    if (subClass == SUB_NONE)
        return;
    subAcc += time;
    while (subAcc >= 1.0f && !dead) {
        subAcc -= 1.0f;
        // gladiator combo runs out
        if (comboN > 0 || parryArmed) {
            if (parryArmed) { parryArmed = false; comboN = 0; comboT = 0.0f; }
            else {
                comboT -= 1.0f;
                if (comboT <= 0.0f) { comboN = 0; comboClobber = comboParry = false; }
            }
        }
        // berserker rage
        if (subClass == SUB_BERSERKER) {
            if (rageState == 1) {
                int d = (rageShield * 25 + 999) / 1000;      // 2.5% a turn, at least 1
                if (d < 1) d = 1;
                rageShield -= d;
                if (rageShield <= 0) {
                    rageShield = 0; rageState = 2; ragePower = 0.0f; rageRecover = 100;
                    showMessage(QString::fromUtf8("ความคลั่งสงบลง"));
                }
            } else if (rageState == 0) {
                if (rageBuf > 0) rageBuf--;
                else if (ragePower > 0.0f) {
                    float g = ragePower < 0.1f ? 0.1f : ragePower;
                    float r = heroHP / (float)heroHT;
                    ragePower -= g * 0.05f * r * r;
                    if (ragePower < 0.0f) ragePower = 0.0f;
                }
            } else if (rageState == 2) {
                if (--rageRecover <= 0) rageState = 0;
            }
        }
        // freerunner momentum
        if (subClass == SUB_FREERUNNER) {
            if (freerunT > 0) {
                if (--freerunT <= 0) freerunCD = 10 + 2 * momStacks;
            } else if (freerunCD > 0) {
                if (--freerunCD <= 0) momStacks = 0;
            } else if (!movedFlag && momStacks > 0) {
                momStacks--;
            }
        }
        movedFlag = false;
        // assassin preparation grows while nothing hunts the hero
        if (subClass == SUB_ASSASSIN) {
            bool hunted = false;
            QVector<Mob>& v = mobs();
            for (int i = 0; i < v.size(); i++)
                if (v[i].alive && v[i].state == MS_HUNTING && fov[v[i].pos]) hunted = true;
            if (prepAttacked || hunted) prepT = 0;
            else if (prepT < 99) prepT++;
            prepAttacked = false;
        }
        if (barkT > 0) barkT--;
        QVector<Mob>& mv = mobs();
        for (int i = 0; i < mv.size(); i++)
            if (mv[i].soulT > 0) mv[i].soulT--;
    }
}

// ------------------------------------------------------------------ the HUD button

QString GameView::subLabel() const
{
    switch (subClass) {
    case SUB_BERSERKER:
        if (rageState == 1) return QString::fromUtf8("คลั่งอยู่ %1").arg(rageShield);
        if (rageState == 2) return QString::fromUtf8("พักฟื้น");
        return QString::fromUtf8("คลั่ง %1%").arg((int)(ragePower * 100));
    case SUB_GLADIATOR:
        return QString::fromUtf8("คอมโบ %1").arg(comboN);
    case SUB_FREERUNNER:
        if (freerunT > 0) return QString::fromUtf8("วิ่ง %1").arg(freerunT);
        if (freerunCD > 0) return QString::fromUtf8("พัก %1").arg(freerunCD);
        return QString::fromUtf8("สปีด %1").arg(momStacks);
    }
    return QString();
}

bool GameView::subReady() const
{
    switch (subClass) {
    case SUB_BERSERKER:  return rageState == 0 && ragePower >= 1.0f;
    case SUB_GLADIATOR:  return comboN >= 2;
    case SUB_FREERUNNER: return freerunT <= 0 && freerunCD <= 0 && momStacks > 0;
    }
    return false;
}

void GameView::subAction()
{
    if (dead || !subReady()) {
        showMessage(QString::fromUtf8("ยังใช้ไม่ได้"));
        return;
    }
    if (subClass == SUB_BERSERKER) {                      // Berserk.startBerserking
        float hp = heroHP / (float)heroHT;
        float inv = 1.0f - hp;
        float mul = 1.0f + 2.0f * inv * inv * inv;
        rageShield = (int)(8.0f * mul + 0.5f) + (isArmor(armor.kind) ? 2 * armor.level : 0);
        rageState = 1;
        playSound(SND_BOSS);
        addFloat(hero.cell(), QString::fromUtf8("คลั่ง! +%1").arg(rageShield), QColor(255, 80, 60));
        heroSpend(1.0f);
    } else if (subClass == SUB_FREERUNNER) {              // Momentum: run twice as fast
        freerunT = momStacks;
        showMessage(QString::fromUtf8("วิ่งเร็ว %1 เทิร์น!").arg(freerunT));
        playSound(SND_EVOKE);
    } else if (subClass == SUB_GLADIATOR) {
        openChoice(CHOOSE_COMBO);
    }
}

// ------------------------------------------------------------------ gladiator combo moves
// Combo.ComboMove: Clobber 2, Slam 4, Parry 6, Crush 8, Fury 10

static const int COMBO_REQ[5] = { 2, 4, 6, 8, 10 };

bool GameView::comboAvailable(int mv) const
{
    if (comboN < COMBO_REQ[mv]) return false;
    if (mv == 0 && comboClobber) return false;
    if (mv == 2 && comboParry) return false;
    return true;
}

void GameView::comboMove(int mv)
{
    if (mv < 0 || mv > 4 || !comboAvailable(mv))
        return;
    if (mv == 2) {                                        // Parry: needs no target
        comboParry = true;
        parryArmed = true;
        comboT = 5.0f;
        showMessage(QString::fromUtf8("เตรียมปัดป้อง · ศัตรูตัวต่อไปที่โจมตีจะถูกสวนกลับ"));
        heroSpend(1.0f);
        return;
    }
    // the target: an adjacent enemy
    Mob* t = 0;
    QVector<Mob>& v = mobs();
    for (int i = 0; i < v.size(); i++)
        if (v[i].alive && cheb(v[i].pos, hero.cell()) == 1 && (v[i].id == attackTarget || !t)) t = &v[i];
    if (!t) {
        showMessage(QString::fromUtf8("ต้องมีศัตรูอยู่ติดตัว"));
        return;
    }
    int tid = t->id;
    int tpos = t->pos;
    int n = comboN;
    int mx = tpos % Level::WIDTH;
    if (mx != hero.x) hero.flip = mx < hero.x;
    hero.anim.restart(&heroAttackAnim);
    heroBusyT = 0.27f;
    int dr = mobInfo(t->type).dr;
    int hits = 1;
    float mul = 1.0f;
    int bonus = 0;
    switch (mv) {
    case 1: bonus = heroDR() * n / 5; break;              // Slam: armour behind the blow
    case 3: mul = 0.25f * n; break;                       // Crush
    case 4: mul = 0.6f; hits = 3; break;                  // Fury
    }
    for (int h = 0; h < hits; h++) {
        Mob* m = mobById(tid);
        if (!m || !m->alive) break;
        int dmg = (int)(heroDamageRoll() * mul + 0.5f) + bonus - Random::IntRange(0, dr);
        if (dmg < 1) dmg = 1;
        damageMob(*m, dmg);
    }
    playSound(SND_HIT);
    Mob* m = mobById(tid);
    if (mv == 0 && m && m->alive) {                       // Clobber: knock back and daze
        comboClobber = true;
        int dx = (tpos % Level::WIDTH > hero.x) - (tpos % Level::WIDTH < hero.x);
        int dy = (tpos / Level::WIDTH > hero.y) - (tpos / Level::WIDTH < hero.y);
        int np = tpos + dx + dy * Level::WIDTH;
        if (np >= 0 && np < Level::LENGTH && level->passable[np] && !mobAt(np) && np != hero.cell()
            && !level->pit[np]) {
            m->fromPos = m->pos;
            m->pos = np;
            m->moveT = 0.0f;
        }
        m->time += 1.0f;
    }
    if (mv == 3) {                                        // Crush: the blow spreads to those next to the target
        QList<int> ids;
        for (int i = 0; i < v.size(); i++)
            if (v[i].alive && v[i].id != tid && cheb(v[i].pos, tpos) == 1) ids << v[i].id;
        for (int k = 0; k < ids.size(); k++) {
            Mob* o = mobById(ids[k]);
            if (!o || !o->alive) continue;
            int d = (int)(heroDamageRoll() * 0.25f * n + 0.5f);
            if (d > 0) damageMob(*o, d);
        }
    }
    if (mv == 1 || mv == 3 || mv == 4) { comboN = 0; comboT = 0.0f; comboClobber = comboParry = false; }
    else comboT = 5.0f;
    prepAttacked = true;
    makeNoise(hero.cell(), 4);
    heroSpend(heroAttackDelay());
}
