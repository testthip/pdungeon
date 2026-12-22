// monsters.cpp - M5a: what makes each monster of the original bestiary special
// (Pixel Dungeon, GPLv3: actors/mobs/Skeleton, Thief, Swarm, Shaman, Bat,
// Brute, Spinner, Elemental, Monk, Warlock, Succubus, Eye, Scorpio .java)
#include "gameview.h"
#include "terrain.h"
#include "rng.h"

#include <QPainter>

static int dist2(int a, int b)
{
    int ax = a % Level::WIDTH, ay = a / Level::WIDTH;
    int bx = b % Level::WIDTH, by = b / Level::WIDTH;
    return qMax(qAbs(ax - bx), qAbs(ay - by));
}

static QString mobName(int type)
{
    return QString::fromUtf8(mobInfo(type).name);
}

static bool isBossType(int t) { return (mobInfo(t).flags & MF_BOSS) != 0; }

static int normalRange(int mn, int mx)
{
    return (Random::IntRange(mn, mx) + Random::IntRange(mn, mx)) / 2;
}

// Ballistica from a monster to the hero: nothing solid in between.
// The eye's beam goes through other monsters; the rest need a clear line.
bool GameView::clearShot(int from, int to, bool pierce)
{
    int x0 = from % Level::WIDTH, y0 = from / Level::WIDTH;
    int x1 = to % Level::WIDTH, y1 = to / Level::WIDTH;
    int dx = qAbs(x1 - x0), dy = qAbs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy, x = x0, y = y0;
    while (x != x1 || y != y1) {
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x += sx; }
        if (e2 < dx) { err += dx; y += sy; }
        int c = x + y * Level::WIDTH;
        if (c == to)
            return true;
        if (level->losBlocking[c] && !level->passable[c])
            return false;
        if (!pierce && mobAt(c))
            return false;
    }
    return true;
}

// does this monster shoot instead of walking up?
bool GameView::mobWantsRanged(const Mob& m, int dist)
{
    const MobInfo& mi = mobInfo(m.type);
    if (mi.ranged == RNG_NONE || dist <= 1)
        return false;
    return clearShot(m.pos, hero.cell(), mi.ranged == RNG_BEAM);
}

void GameView::addZap(int from, int to, const QColor& c)
{
    playSound(SND_ZAP, 80);
    Zap z;
    z.from = from;
    z.to = to;
    z.color = c;
    z.t = 0.3f;
    zaps.append(z);
}

void GameView::mobRanged(Mob& m)
{
    const MobInfo& mi = mobInfo(m.type);
    int hc = hero.cell();
    int hx = hc % Level::WIDTH, mx = m.pos % Level::WIDTH;
    if (hx != mx)
        m.flip = hx < mx;
    m.anim.restart(mi.attackAnim);
    QColor col = mi.ranged == RNG_LIGHTNING ? QColor(200, 230, 255)
               : mi.ranged == RNG_BOLT ? QColor(120, 40, 160)
               : mi.ranged == RNG_BEAM ? QColor(255, 60, 200)
               : mi.ranged == RNG_DART ? QColor(235, 235, 235) : QColor(150, 220, 60);
    addZap(m.pos, hc, col);
    makeNoise(m.pos, 3);

    // lightning and the beam are magic: armor does not stop them
    bool magic = mi.ranged == RNG_LIGHTNING || mi.ranged == RNG_BEAM;
    if (Random::Float((float)mi.attack) < Random::Float((float)heroDefenseSkill())) {
        useSkill(SK_DODGE, 2);
        addFloat(hc, QString::fromUtf8("หลบ"), QColor(200, 220, 255));
        return;
    }
    int dmg = normalRange(mi.rMin, mi.rMax);
    if (mi.ranged == RNG_LIGHTNING && level->water[hc] && levitateT <= 0)
        dmg = dmg * 3 / 2;                // Shaman: wet heroes take more
    if (!magic) {
        if (isArmor(armor.kind)) useSkill(SK_ARMOUR, 2);
        dmg -= Random::IntRange(0, heroDR());
    }
    if (dmg < 0) dmg = 0;
    if (mi.ranged == RNG_SPIT && Random::Int(2) == 0) {   // Scorpio: Cripple
        slowT = qMax(slowT, 5);
        showMessage(QString::fromUtf8("พิษแมงป่องทำให้ขาชา!"));
    }
    damageHero(dmg, m.type);
}

// after a melee hit landed for `dmg` (before it reaches the hero)
int GameView::mobHitSpecial(Mob& m, int dmg)
{
    switch (m.type) {
    case MOB_BAT: {                       // Bat: drinks blood, then flies off
        int heal = qMin(dmg, m.HT - m.HP);
        if (heal > 0) {
            m.HP += heal;
            addFloat(m.pos, QString("+%1").arg(heal), QColor(120, 255, 120));
        }
        m.terrorT = 2;
        break;
    }
    case MOB_ALBINO:                      // Albino: makes you bleed (here as slow poison)
        if (Random::Int(2) == 0) {
            poisonT = qMax(poisonT, Random::IntRange(2, 3));
            showMessage(QString::fromUtf8("เลือดไหลไม่หยุด!"));
        }
        break;
    case MOB_CAUSTIC:                     // Caustic slime: ooze burns (here as poison)
        poisonT = qMax(poisonT, 5);
        showMessage(QString::fromUtf8("เมือกกัดกร่อนติดตัว!"));
        break;
    case MOB_THIEF:
        if (m.loot.kind < 0)
            thiefSteal(m);
        break;
    case MOB_SPINNER:
        if (Random::Int(2) == 0) {
            poisonT = qMax(poisonT, Random::IntRange(7, 9));
            showMessage(QString::fromUtf8("ถูกพิษแมงมุม!"));
        }
        break;
    case MOB_ELEMENTAL:
        if (Random::Int(2) == 0 && !level->water[hero.cell()])
            igniteHero();
        break;
    case MOB_MONK:                        // Monk: knocks the weapon out of your hands
        if (Random::Int(6) == 0 && isWeapon(weapon.kind) && !weapon.cursed)
            monkDisarm();
        break;
    case MOB_SUCCUBUS:                    // Succubus: charm (here: dazed)
        if (Random::Int(3) == 0) {
            confuseT = qMax(confuseT, Random::IntRange(2, 4));
            showMessage(QString::fromUtf8("ต้องมนต์เสน่ห์ซัคคิวบัส! (มึนงง)"));
        }
        break;
    case MOB_SCORPIO:
        if (Random::Int(2) == 0)
            slowT = qMax(slowT, 5);
        break;
    case MOB_FIST_BURN:                   // burning fist sets you alight
        if (!level->water[hero.cell()])
            igniteHero();
        break;
    case MOB_FIST_ROT:                    // rotting fist: rot poisons
        if (Random::Int(2) == 0) {
            poisonT = qMax(poisonT, Random::IntRange(6, 9));
            showMessage(QString::fromUtf8("กำปั้นเน่าทำให้ติดพิษ!"));
        }
        break;
    }
    return dmg;
}

// melee damage roll, Brute gets mad when badly hurt
int GameView::mobDamageRoll(Mob& m)
{
    const MobInfo& mi = mobInfo(m.type);
    if (m.type == MOB_BRUTE && m.HP * 4 < m.HT) {
        if (!m.alerted && m.alertT <= 0.0f)
            addFloat(m.pos, QString::fromUtf8("คลั่ง!"), QColor(255, 80, 40));
        return normalRange(10, 40);
    }
    if (m.type == MOB_GOO && m.bossF)
        return normalRange(5, 30);         // pumped up: a crushing blow
    if (m.type == MOB_GNOLL_GUARD && dist2(m.pos, hero.cell()) > 1) {
        showMessage(QString::fromUtf8("ยามแทงทวนจากระยะไกล!"));
        return normalRange(16, 22);
    }
    return normalRange(mi.dmgMin, mi.dmgMax);
}

// Thief.steal: one thing from the backpack (not what you wear), then run
void GameView::thiefSteal(Mob& m)
{
    QList<int> cand;
    for (int i = 0; i < bag.size(); i++)
        if (bag[i].kind != IK_DEW_VIAL)
            cand << i;
    if (cand.isEmpty())
        return;
    int i = cand[Random::Int(cand.size())];
    Item it = bag[i];
    if (it.stackable() && it.quantity > 1) {
        bag[i].quantity--;
        it.quantity = 1;
    } else {
        bag.removeAt(i);
    }
    m.loot = it;
    m.terrorT = 1000;                     // runs for good
    showMessage(QString::fromUtf8("%1ขโมย %2 ไปแล้ววิ่งหนี!").arg(mobName(m.type)).arg(itemName(it)));
}

void GameView::monkDisarm()
{
    Item w = weapon;
    int hc = hero.cell();
    for (int tries = 0; tries < 30; tries++) {
        int c = hc + (Random::Int(3) - 1) + (Random::Int(3) - 1) * Level::WIDTH;
        if (c == hc || c < 0 || c >= Level::LENGTH || !level->passable[c] || level->pit[c] || inShop(c))
            continue;
        weapon = Item();
        dropItem(c, w);
        showMessage(QString::fromUtf8("พระคนแคระปัด%1หลุดมือ!").arg(itemName(w)));
        return;
    }
}

// Swarm.defenseProc: a swarm hit hard enough splits in two
void GameView::swarmSplit(Mob& m, int dmg)
{
    if (m.type != MOB_SWARM || dmg <= 0 || m.HP < dmg + 2)
        return;
    QList<int> free;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            int x = m.pos % Level::WIDTH + dx, c = m.pos + dx + dy * Level::WIDTH;
            if ((dx || dy) && x >= 0 && x < Level::WIDTH && c >= 0 && c < Level::LENGTH
                && level->passable[c] && !mobAt(c) && c != hero.cell())
                free << c;
        }
    if (free.isEmpty())
        return;
    int half = (m.HP - dmg) / 2;
    Mob clone = m;
    clone.id = nextMobId++;
    clone.pos = clone.fromPos = free[Random::Int(free.size())];
    clone.HP = half;
    clone.loot.kind = -1;
    clone.state = MS_HUNTING;
    clone.target = hero.cell();
    clone.time = gameTime + 1.0f;
    m.HP -= half;
    mobs().append(clone);                 // careful: m may move in memory now
}

// M5c: the class action: the mage's wand of magic missile, the huntress's boomerang
void GameView::classAction()
{
    if (dead || !hasClassAction())
        return;
    Mob* m = nearestVisibleEnemy();
    if (!m) {
        showMessage(QString::fromUtf8("ไม่มีศัตรูในสายตา"));
        return;
    }
    int dx = qAbs(m->pos % Level::WIDTH - hero.x), dy = qAbs(m->pos / Level::WIDTH - hero.y);
    if (qMax(dx, dy) > 8) {
        showMessage(QString::fromUtf8("ไกลเกินไป"));
        return;
    }
    int mc = m->pos;
    int mid = m->id;
    if (heroClass == 1) {
        if (wandCharges <= 0) {
            showMessage(QString::fromUtf8("ไม้เวทหมดประจุ · รอชาร์จ หรือกินอาหาร"));
            return;
        }
        wandCharges--;
        addZap(hero.cell(), mc, QColor(120, 200, 255));
        int dmg = Random::IntRange(3, 7) + heroLvl / 3 + skLvl[SK_MAGIC] / 3;
        useSkill(SK_MAGIC, 3);       // WandOfMagicMissile: magic ignores armor
        autoFight = false;
        hero.flip = mc % Level::WIDTH < hero.x;
        damageMob(*m, dmg);
        subWandHit(mid);
        makeNoise(hero.cell(), 3);
        heroSpend(1.0f);
        return;
    }
    // huntress: boomerang, a thrown weapon that comes back
    addZap(hero.cell(), mc, QColor(230, 200, 120));
    hero.flip = mc % Level::WIDTH < hero.x;
    bool helpless = m->state == MS_SLEEPING || !m->enemySeen || m->paralyzeT > 0;
    int def = helpless ? 0 : mobInfo(m->type).defense;
    autoFight = false;
    if (def == 0 || Random::Float((float)heroAttackSkill() * 1.2f) >= Random::Float((float)def)) {
        int over = qMax(0, heroStr - 11);
        int dmg = Random::IntRange(2, 6) + over / 2 + heroLvl / 4 + bonusDmg;   // excess strength helps thrown weapons
        if (!(subClass == 7 && qMax(qAbs(mc % Level::WIDTH - hero.x), qAbs(mc / Level::WIDTH - hero.y)) > 1))
            dmg -= Random::IntRange(0, mobInfo(m->type).dr);
        if (dmg < 0) dmg = 0;
        damageMob(*m, dmg);
    } else {
        addFloat(mc, QString::fromUtf8("หลบ"), QColor(200, 220, 255));
    }
    makeNoise(hero.cell(), 2);
    heroSpend(1.0f);
}

// M5d: the god's power
void GameView::godAction()
{
    if (dead || god <= 0)
        return;
    if (piety >= godCost(god))
        playSound(SND_EVOKE);
    int cost = godCost(god);
    if (piety < cost) {
        showMessage(QString::fromUtf8("ศรัทธาไม่พอ (%1/%2) · ฆ่าศัตรูเพื่อสะสม").arg(piety).arg(cost));
        return;
    }
    autoFight = false;
    switch (god) {
    case 1: {                                   // Trog: berserk
        godT = 15; godBuff = 1;
        int h = qMin(5, heroHT - heroHP);
        heroHP += h;
        addFloat(hero.cell(), QString::fromUtf8("คลั่ง!"), QColor(255, 80, 60));
        showMessage(QString::fromUtf8("ทร็อกประทานความคลั่ง!"));
        break;
    }
    case 2: {                                   // Xom: chaos
        int r = Random::Int(5);
        if (r == 0) {
            int h = qMin(heroHT * 3 / 10 + 1, heroHT - heroHP);
            heroHP += h;
            showMessage(QString::fromUtf8("ซอมหัวเราะ · ฟื้นเลือด %1").arg(h));
        } else if (r == 1) {
            int n = 0;
            QVector<Mob>& v = mobs();
            for (int i = 0; i < v.size(); i++)
                if (v[i].alive && fov[v[i].pos]) {
                    addZap(hero.cell(), v[i].pos, QColor(255, 120, 255));
                    damageMob(v[i], Random::IntRange(3, 8) + depth / 2);
                    n++;
                }
            showMessage(n ? QString::fromUtf8("ซอมสาดพลังโกลาหลใส่ศัตรู!") : QString::fromUtf8("ซอมสาดพลังใส่ความว่างเปล่า"));
        } else if (r == 2) {
            gainExp(heroMaxExp() / 3 + 1);
            showMessage(QString::fromUtf8("ซอมมอบประสบการณ์"));
        } else if (r == 3) {
            slowT = 6;
            showMessage(QString::fromUtf8("ซอมเล่นตลก · คุณเชื่องช้าลง!"));
        } else {
            godT = 10; godBuff = 2;
            showMessage(QString::fromUtf8("ซอมอวยพรเล็กน้อย · แข็งแกร่งขึ้นชั่วคราว"));
        }
        break;
    }
    case 3: {                                   // Ru: sacrifice
        if (heroHT <= 12) {
            showMessage(QString::fromUtf8("รุไม่รับ · เลือดสูงสุดน้อยเกินไป"));
            return;
        }
        heroHT -= 3;
        if (heroHP > heroHT) heroHP = heroHT;
        if (Random::Int(2)) { bonusDmg++; showMessage(QString::fromUtf8("สละเลือดสูงสุด 3 · พลังโจมตีถาวร +1")); }
        else                { bonusDR++;  showMessage(QString::fromUtf8("สละเลือดสูงสุด 3 · เกราะถาวร +1")); }
        break;
    }
    case 4: {                                   // Gozag: pay for a blessing
        int price = 40 + 10 * depth;
        if (gold < price) {
            showMessage(QString::fromUtf8("โกซากเรียกค่าอวยพร %1 ทอง").arg(price));
            return;
        }
        gold -= price;
        heroHP = heroHT;
        poisonT = 0;
        showMessage(QString::fromUtf8("จ่าย %1 ทอง · โกซากรักษาคุณจนหายดี").arg(price));
        break;
    }
    case 5:                                     // Okawaru: heroism
        godT = 20; godBuff = 2;
        addFloat(hero.cell(), QString::fromUtf8("วีรบุรุษ!"), QColor(255, 220, 90));
        showMessage(QString::fromUtf8("โอคาวารุประทานพลังวีรบุรุษ!"));
        break;
    case 7: {                                   // Elyvilon: heal and cleanse
        int hh = qMin(heroHT / 2 + 1, heroHT - heroHP);
        heroHP += hh; poisonT = 0; burnT = 0; slowT = 0;
        addFloat(hero.cell(), QString::fromUtf8("+%1").arg(hh), QColor(120, 255, 140));
        showMessage(QString::fromUtf8("เอลิวิลอนรักษาคุณ · ฟื้นเลือด %1 และล้างสถานะร้าย").arg(hh));
        break;
    }
    case 8: {                                   // Makhleb: slaughter
        int n = 0, healed = 0;
        QVector<Mob>& v = mobs();
        for (int i = 0; i < v.size(); i++)
            if (v[i].alive && fov[v[i].pos]) {
                addZap(hero.cell(), v[i].pos, QColor(255, 60, 40));
                int d = Random::IntRange(4, 9) + depth / 2 + skLvl[SK_MAGIC] / 3;
                damageMob(v[i], d);
                n++;
                if (!v[i].alive) healed += 3;
            }
        if (!n) { showMessage(QString::fromUtf8("ไม่มีศัตรูในสายตา")); return; }
        healed = qMin(healed, heroHT - heroHP);
        heroHP += healed;
        useSkill(SK_MAGIC, 3);
        makeNoise(hero.cell(), 4);
        showMessage(QString::fromUtf8("เมคลอบสังหารศัตรู! ฟื้นเลือด %1").arg(healed));
        break;
    }
    default: {                                  // Vehumet: fire bolt
        Mob* m = nearestVisibleEnemy();
        if (!m) {
            showMessage(QString::fromUtf8("ไม่มีศัตรูในสายตา"));
            return;
        }
        addZap(hero.cell(), m->pos, QColor(255, 140, 40));
        hero.flip = m->pos % Level::WIDTH < hero.x;
        damageMob(*m, Random::IntRange(5, 10) + heroLvl / 2 + skLvl[SK_MAGIC] / 3);
        useSkill(SK_MAGIC, 3);
        makeNoise(hero.cell(), 3);
        break;
    }
    }
    piety -= cost;
    heroSpend(1.0f);
}

// Skeleton.die: bones fly out and hurt whoever stands next to it
void GameView::mobDeathSpecial(Mob& m)
{
    if (m.type == MOB_NECRO && m.bossF > 0) {
        Mob* sk = mobById(m.bossF - 1);
        if (sk && sk->alive && sk->type == MOB_NECRO_SKEL)
            killMob(*sk);
    }
    if ((m.type == MOB_SKELETON || m.type == MOB_NECRO_SKEL) && dist2(m.pos, hero.cell()) <= 1 && !dead) {
        int dmg = normalRange(2, 10) - Random::IntRange(0, heroDR() / 2);
        if (dmg > 0) {
            showMessage(QString::fromUtf8("กระดูกระเบิดกระจาย!"));
            damageHero(dmg, m.type);
        }
    }
    if (isBossType(m.type)) {
        switch (m.type) {
        case MOB_GOO:   dropItem(m.pos, Item(IK_SCROLL_UPGRADE)); break;
        case MOB_TENGU: dropItem(m.pos, Item(IK_POTION_STRENGTH));
            if (subClass == 0) {
                subOffer = true;
                showMessage(QString::fromUtf8("เท็งงุทิ้งหน้ากากแห่งความเชี่ยวชาญไว้!"));
            }
            break;
        case MOB_DM300: dropItem(m.pos, Item(IK_SCROLL_UPGRADE)); break;
        case MOB_KING:  dropItem(m.pos, Item(IK_POTION_STRENGTH)); {
                int c = freeCellNear(m.pos, 1, 2);
                if (c >= 0) dropItem(c, Item(IK_SCROLL_UPGRADE));
            } break;
        case MOB_YOG: {                    // everything of Yog dies with it
            QVector<Mob>& v = mobs();
            for (int i = 0; i < v.size(); i++)
                if (v[i].alive && (v[i].type == MOB_LARVA || v[i].type == MOB_FIST_BURN || v[i].type == MOB_FIST_ROT)) {
                    v[i].alive = false; v[i].HP = 0; v[i].dieT = 1.0f; v[i].anim.restart(mobInfo(v[i].type).die);
                }
        } break;
        }
        if (!bossAlive()) {
            bossKeyDrop(m);
            showMessage(QString::fromUtf8("%1พ่ายแล้ว! มีกุญแจโครงกระดูกหล่นไว้").arg(mobName(m.type)));
        }
    }
    if (m.loot.kind >= 0) {               // the thief drops what it stole
        dropItem(m.pos, m.loot);
        m.loot.kind = -1;
    }
}

// ------------------------------------------------------------------ M5b bosses
// (actors/mobs/Goo, Tengu, DM300, King, Yog .java, simplified)

bool GameView::bossAlive() const
{
    const QVector<Mob>& v = const_cast<GameView*>(this)->mobs();
    for (int i = 0; i < v.size(); i++)
        if (v[i].alive && isBossType(v[i].type))
            return true;
    return false;
}

int GameView::countMobs(int type) const
{
    const QVector<Mob>& v = const_cast<GameView*>(this)->mobs();
    int n = 0;
    for (int i = 0; i < v.size(); i++)
        if (v[i].alive && v[i].type == type)
            n++;
    return n;
}

int GameView::fistsAlive() const { return countMobs(MOB_FIST_BURN) + countMobs(MOB_FIST_ROT); }

// a free cell between minR and maxR steps from `cell`
int GameView::freeCellNear(int cell, int minR, int maxR)
{
    for (int tries = 0; tries < 80; tries++) {
        int dx = Random::IntRange(-maxR, maxR), dy = Random::IntRange(-maxR, maxR);
        int x = cell % Level::WIDTH + dx, y = cell / Level::WIDTH + dy;
        if (!Level::inside(x, y))
            continue;
        int c = x + y * Level::WIDTH;
        int d = qMax(qAbs(dx), qAbs(dy));
        if (d < minR || !level->passable[c] || level->avoid[c] || level->pit[c] || mobAt(c)
            || c == hero.cell() || c == level->exit || c == level->entrance)
            continue;
        return c;
    }
    return -1;
}

// may reallocate the mob list: pointers to other mobs become stale
Mob* GameView::spawnMobAt(int type, int cell)
{
    if (type == MOB_TENGU || type == MOB_DM300 || type == MOB_KING || type == MOB_YOG || type == MOB_GOO)
        playSound(SND_BOSS, 80);
    Mob n;
    n.id = nextMobId++;
    n.type = type;
    n.pos = n.fromPos = cell;
    n.HT = n.HP = mobInfo(type).HT;
    n.state = MS_HUNTING;
    n.target = hero.cell();
    n.enemySeen = true;
    n.time = gameTime + 1.0f;
    n.flip = hero.x < cell % Level::WIDTH;
    n.anim.play(mobInfo(type).idle);
    QVector<Mob>& v = mobs();
    v.append(n);
    return &v.last();
}

void GameView::spawnBoss()
{
    Level& L = *level;
    if (L.bossLayout) {
        if (L.bossKind() == 1) {           // the Goo sleeps in the big room by the exit
            for (int tries = 0; tries < 400; tries++) {
                int x = Random::Int(L.bossL + 1, L.bossR), y = Random::Int(L.bossT + 1, L.bossB);
                int c = x + y * Level::WIDTH;
                if (!L.passable[c] || L.avoid[c] || c == L.exit || mobAt(c))
                    continue;
                Mob* m = spawnMobAt(MOB_GOO, c);
                m->state = MS_SLEEPING;
                m->target = -1;
                m->enemySeen = false;
                break;
            }
        } else if (L.bossKind() == 2 && L.ironKeyCell >= 0) {
            dropItem(L.ironKeyCell, Item(IK_IRON_KEY));
        }
        return;                            // the other bosses come when the hero steps out
    }
    // plain floor from an old save: the boss sleeps near the exit
    static const int BOSS[5] = { MOB_GOO, MOB_TENGU, MOB_DM300, MOB_KING, MOB_YOG };
    int type = BOSS[depth / 5 - 1];
    int cell = freeCellNear(level->exit, 2, 6);
    if (cell < 0)
        return;
    Mob* m = spawnMobAt(type, cell);
    m->state = MS_SLEEPING;
    m->target = -1;
    m->enemySeen = false;
}

// Level.press on the boss floors: stepping into the arena / out of the start room
void GameView::bossStep(int cell)
{
    Level& L = *level;
    int k = L.bossKind();
    if (!k || !L.bossLayout || (L.bossState & Level::ST_ENTERED) || dead)
        return;
    int cx = cell % Level::WIDTH, cy = cell / Level::WIDTH;
    QVector<int> spots;
    switch (k) {
    case 2: {
        if (!(cx > L.bossL && cx < L.bossR && cy > L.bossT && cy < L.bossB))
            return;
        L.bossState |= Level::ST_ENTERED;
        for (int y = L.bossT + 1; y < L.bossB; y++)
            for (int x = L.bossL + 1; x < L.bossR; x++) {
                int c = x + y * Level::WIDTH;
                if (c != cell && L.passable[c] && !mobAt(c) && c != L.exit)
                    spots << c;
            }
        if (spots.isEmpty())
            return;
        spawnMobAt(MOB_TENGU, spots[Random::Int(spots.size())]);
        setCell(L.arenaDoor, Terrain::LOCKED_DOOR);
        showMessage(QString::fromUtf8("เท็งงุ: จับได้แล้ว! ประตูล็อกอยู่ข้างหลังคุณ"));
        break;
    }
    case 3: {
        if (!(cx < L.homeL || cx > L.homeR || cy < L.homeT || cy > L.homeB))
            return;
        L.bossState |= Level::ST_ENTERED;
        for (int c = 0; c < Level::LENGTH; c++) {
            int x = c % Level::WIDTH, y = c / Level::WIDTH;
            bool outside = x < L.homeL || x > L.homeR || y < L.homeT || y > L.homeB;
            if (outside && L.passable[c] && !L.avoid[c] && !mobAt(c) && !fov[c])
                spots << c;
        }
        if (spots.isEmpty())
            return;
        spawnMobAt(MOB_DM300, spots[Random::Int(spots.size())]);
        setCell(L.arenaDoor, Terrain::WALL);
        showMessage(QString::fromUtf8("ประตูหินปิดตามหลังคุณ! DM-300: พบบุคคลไม่ได้รับอนุญาต"));
        break;
    }
    case 4: {
        if (cy >= L.arenaDoor / Level::WIDTH)
            return;
        L.bossState |= Level::ST_ENTERED;
        for (int c = 0; c < Level::LENGTH; c++)
            if (c / Level::WIDTH < L.arenaDoor / Level::WIDTH && L.passable[c] && !L.avoid[c] && !mobAt(c)
                && c != cell && !fov[c])
                spots << c;
        if (spots.isEmpty())
            for (int c = 0; c < Level::LENGTH; c++)
                if (c / Level::WIDTH < L.arenaDoor / Level::WIDTH && L.passable[c] && !mobAt(c) && c != cell
                    && dist2(c, cell) > 3)
                    spots << c;
        if (spots.isEmpty())
            return;
        spawnMobAt(MOB_KING, spots[Random::Int(spots.size())]);
        setCell(L.arenaDoor, Terrain::LOCKED_DOOR);
        showMessage(QString::fromUtf8("ราชาคนแคระ: บังอาจ! ประตูถูกล็อก"));
        break;
    }
    case 5: {
        if (cell == L.entrance)
            return;
        L.bossState |= Level::ST_ENTERED;
        for (int x = L.homeL; x <= L.homeR; x++) {
            setCell(L.homeT * Level::WIDTH + x, Terrain::EMPTY_SP);
            setCell(L.homeB * Level::WIDTH + x, Terrain::EMPTY_SP);
        }
        for (int y = L.homeT; y <= L.homeB; y++) {
            setCell(y * Level::WIDTH + L.homeL, Terrain::EMPTY_SP);
            setCell(y * Level::WIDTH + L.homeR, Terrain::EMPTY_SP);
        }
        sealStairs();
        for (int c = 0; c < Level::LENGTH; c++)
            if (L.passable[c] && !L.avoid[c] && !mobAt(c) && !fov[c] && dist2(c, cell) > 4)
                spots << c;
        if (!spots.isEmpty())
            spawnMobAt(MOB_YOG, spots[Random::Int(spots.size())]);
        showMessage(QString::fromUtf8("กำแพงรอบห้องสลายไปในเปลวไฟ! บันไดขึ้นหายไป"));
        break;
    }
    }
    fovDirty = true;
    updateFov();
}

// the way up is blocked while the boss lives
void GameView::sealStairs()
{
    Level& L = *level;
    if (L.bossState & Level::ST_SEALED)
        return;
    L.bossState |= Level::ST_SEALED;
    setCell(L.entrance, L.bossKind() == 1 ? (int)Terrain::WATER_TILES : (int)Terrain::EMPTY_SP);
}

void GameView::unsealStairs()
{
    Level& L = *level;
    if (!(L.bossState & Level::ST_SEALED))
        return;
    L.bossState &= ~Level::ST_SEALED;
    setCell(L.entrance, Terrain::ENTRANCE);
}

// the boss is dead: its key drops where it fell and the way on opens
void GameView::bossKeyDrop(const Mob& m)
{
    Level& L = *level;
    if (!L.bossLayout || (L.bossState & Level::ST_KEY))
        return;
    L.bossState |= Level::ST_KEY;
    dropItem(m.pos, Item(IK_SKELETON_KEY));
    switch (L.bossKind()) {
    case 2: case 4: setCell(L.arenaDoor, Terrain::DOOR); break;
    case 3:         setCell(L.arenaDoor, Terrain::EMPTY_DECO); break;
    case 5:         unsealStairs(); break;
    case 1:         unsealStairs(); break;
    }
    fovDirty = true;
}

// stepping on a key picks it up at once (keys are not in the bag)
void GameView::autoPickKeys(int cell)
{
    Heap* h = heapAt(cell);
    if (!h)
        return;
    QStringList got;
    for (int i = h->items.size() - 1; i >= 0; i--)
        if (isKey(h->items[i].kind)) {
            bagAdd(h->items[i]);
            got << itemName(h->items[i]);
            h->items.removeAt(i);
        }
    if (h->items.isEmpty()) {
        QList<Heap>& hs = heaps();
        for (int i = 0; i < hs.size(); i++)
            if (hs[i].pos == cell) { hs.removeAt(i); break; }
    }
    if (!got.isEmpty())
        showMessage(QString::fromUtf8("ได้ ") + got.join(", "));
}

// a boss turn that replaces normal behaviour. returns true if the turn is used up
// ----------------------------------------------------------- M7 monsters
// (Shattered Pixel Dungeon: Necromancer, Ghoul, RipperDemon; GnollGuard in mobAct)

// Necromancer: raises a skeleton beside the hero, then heals it. bossT = summon cell+1, bossF = skeleton id+1
bool GameView::necroAct(Mob& m, bool sees, int dist)
{
    int hc = hero.cell();
    int hx = hero.x, mx = m.pos % Level::WIDTH;
    Mob* sk = m.bossF > 0 ? mobById(m.bossF - 1) : 0;
    if (sk && (!sk->alive || sk->type != MOB_NECRO_SKEL)) { sk = 0; m.bossF = 0; }
    if (m.bossT > 0) {                       // the spell is done: the skeleton rises
        int c = m.bossT - 1;
        m.bossT = 0;
        if (c != hc && !mobAt(c) && level->passable[c]) {
            int id = m.id;
            Mob* n = spawnMobAt(MOB_NECRO_SKEL, c);
            n->HP = 20;
            n->time = gameTime + 1.0f;
            int nid = n->id;
            Mob* me = mobById(id);
            if (me) { me->bossF = nid + 1; me->time += 1.0f; }
            addFloat(c, QString::fromUtf8("โครงกระดูกผุดขึ้นมา!"), QColor(200, 160, 255));
        } else {
            m.time += 1.0f;
        }
        return true;
    }
    if (sees && dist <= 4 && !sk) {          // choose a cell next to the hero
        int best = -1, bd = 1000;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int x = hero.x + dx, y = hero.y + dy, c = x + y * Level::WIDTH;
                if ((!dx && !dy) || x < 0 || x >= Level::WIDTH || y < 0 || y >= Level::HEIGHT) continue;
                if (!level->passable[c] || mobAt(c) || !fov[c]) continue;
                int d = dist2(m.pos, c);
                if (d < bd) { bd = d; best = c; }
            }
        if (best >= 0) {
            m.bossT = best + 1;
            if (hx != mx) m.flip = hx < mx;
            m.anim.restart(mobInfo(m.type).attackAnim);
            addZap(m.pos, best, QColor(180, 120, 255));
            showMessage(QString::fromUtf8("นักเรียกวิญญาณร่ายคาถา!"));
            interruptHero();
            m.time += 1.0f;
            return true;
        }
    }
    if (sk && sk->HP < sk->HT && fov[sk->pos]) {   // heal the skeleton by a fifth
        int h = qMin(sk->HT / 5, sk->HT - sk->HP);
        sk->HP += h;
        addZap(m.pos, sk->pos, QColor(120, 255, 120));
        addFloat(sk->pos, QString("+%1").arg(h), QColor(120, 255, 120));
        m.anim.restart(mobInfo(m.type).attackAnim);
        m.time += 1.0f;
        return true;
    }
    if (dist <= 1) {                         // it cannot attack: keeps away
        m.time += 1.0f;
        return true;
    }
    return false;
}

// RipperDemon: strikes twice per turn and leaps at a hero 3+ cells away.
// bossT = leap cell+1 (prepared), bossF = turns until it may leap again
bool GameView::ripperAct(Mob& m, bool sees, int dist)
{
    int hc = hero.cell();
    if (m.bossF > 0) m.bossF--;
    if (m.bossT > 0) {                       // the leap
        int c = m.bossT - 1;
        m.bossT = 0;
        m.bossF = Random::IntRange(2, 4);
        int land = c;
        bool hit = (c == hc);
        if (hit || mobAt(c)) {
            land = -1; int bd = 1000;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int x = c % Level::WIDTH + dx, y = c / Level::WIDTH + dy, n = x + y * Level::WIDTH;
                    if ((!dx && !dy) || x < 0 || x >= Level::WIDTH || y < 0 || y >= Level::HEIGHT) continue;
                    if (!level->passable[n] || mobAt(n) || n == hc) continue;
                    int d = dist2(m.pos, n);
                    if (d < bd) { bd = d; land = n; }
                }
        }
        if (land >= 0 && !mobAt(land) && land != hc) {
            mobStepTo(m, land);
            m.moveT = 0.0f;
        }
        if (hit) {                           // infinite accuracy: it bleeds you
            int dmg = (int)(0.75f * mobDamageRoll(m));
            poisonT = qMax(poisonT, dmg);
            showMessage(QString::fromUtf8("ปีศาจฉีกกระโจนใส่! เลือดไหลไม่หยุด"));
            addFloat(hc, QString::fromUtf8("เลือดไหล"), QColor(255, 60, 60));
        }
        m.time += 1.0f;
        return true;
    }
    if (sees && dist <= 1) {
        mobAttack(m);
        m.time += 0.5f;                      // attackDelay * 0.5
        return true;
    }
    if (sees && m.bossF <= 0 && dist >= 3 && clearShot(m.pos, hc, false)) {
        m.bossT = hc + 1;
        m.target = hc;
        showMessage(QString::fromUtf8("ปีศาจฉีกเตรียมกระโจนใส่!"));
        interruptHero();
        m.time += 1.0f;
        return true;
    }
    return false;
}

// is there another standing ghoul close enough to keep m's life-link?
bool GameView::ghoulHost(const Mob& m)
{
    QVector<Mob>& v = mobs();
    for (int i = 0; i < v.size(); i++)
        if (v[i].alive && v[i].type == MOB_GHOUL && v[i].id != m.id && dist2(v[i].pos, m.pos) <= 5)
            return true;
    return false;
}

// Ghoul: a ghoul comes in pairs (bossT = partner id+1)
bool GameView::ghoulAct(Mob& m)
{
    if (m.bossT > 0)
        return false;
    int c4[4] = { m.pos + 1, m.pos - 1, m.pos + Level::WIDTH, m.pos - Level::WIDTH };
    QList<int> cand;
    for (int k = 0; k < 4; k++) {
        int n = c4[k];
        if (n < 0 || n >= Level::LENGTH) continue;
        if (k < 2 && n / Level::WIDTH != m.pos / Level::WIDTH) continue;
        if (level->passable[n] && !mobAt(n) && n != hero.cell())
            cand << n;
    }
    if (cand.isEmpty()) {
        m.bossT = -1;                        // no room: stays a loner
        return false;
    }
    int id = m.id, st = m.state;
    Mob* child = spawnMobAt(MOB_GHOUL, cand[Random::Int(cand.size())]);
    child->state = st == MS_SLEEPING ? MS_SLEEPING : MS_WANDERING;
    child->enemySeen = false;
    child->bossT = id + 1;
    int cid = child->id;
    Mob* me = mobById(id);
    if (me) me->bossT = cid + 1;
    return true;                             // m may be stale now
}

// a dying ghoul with a friend near crumples, and rises again later
bool GameView::ghoulGoDown(Mob& m)
{
    if (m.down || !ghoulHost(m))
        return false;
    m.bossF++;                               // times downed
    m.down = 1;
    m.alive = false;
    m.HP = 0;
    m.dieT = 1.0f;
    m.reviveT = gameTime + 5.0f * m.bossF;
    m.anim.restart(mobInfo(m.type).die);
    if (attackTarget == m.id)
        attackTarget = -1;
    showMessage(QString::fromUtf8("กูลล้มลง... แต่ยังไม่ตาย!"));
    return true;
}

void GameView::ghoulRevive()
{
    QVector<Mob>& v = mobs();
    for (int i = v.size() - 1; i >= 0; i--) {
        Mob& m = v[i];
        if (m.alive || !m.down)
            continue;
        if (!ghoulHost(m)) {                 // nobody keeps it alive any more
            m.down = 0;
            m.dieT = 1.0f;
            continue;
        }
        if (gameTime < m.reviveT)
            continue;
        int c = m.pos;
        if (mobAt(c) || c == hero.cell()) {
            c = -1;
            for (int dy = -1; dy <= 1 && c < 0; dy++)
                for (int dx = -1; dx <= 1 && c < 0; dx++) {
                    int x = m.pos % Level::WIDTH + dx, y = m.pos / Level::WIDTH + dy, n = x + y * Level::WIDTH;
                    if ((!dx && !dy) || x < 0 || x >= Level::WIDTH || y < 0 || y >= Level::HEIGHT) continue;
                    if (level->passable[n] && !mobAt(n) && n != hero.cell()) c = n;
                }
            if (c < 0) continue;             // no room yet
        }
        m.pos = m.fromPos = c;
        m.moveT = 1.0f;
        m.down = 0;
        m.alive = true;
        m.HP = qMax(1, m.HT / 10);
        m.state = MS_HUNTING;
        m.enemySeen = true;
        m.target = hero.cell();
        m.time = gameTime + 1.0f;
        m.anim.play(mobInfo(m.type).idle);
        addFloat(m.pos, QString("+%1").arg(m.HP), QColor(120, 255, 120));
        if (fov[m.pos])
            showMessage(QString::fromUtf8("กูลลุกขึ้นอีกครั้ง!"));
    }
}

bool GameView::bossAct(Mob& m)
{
    bool sees = fov[m.pos] && invisT <= 0;
    int dist = dist2(m.pos, hero.cell());
    switch (m.type) {
    case MOB_GOO:
        if (level->water[m.pos] && m.HP < m.HT)
            m.HP++;                        // Goo heals in water
        if (m.state == MS_HUNTING && dist <= 1 && !m.bossF && Random::Int(3) == 0) {
            m.bossF = 1;
            addFloat(m.pos, QString::fromUtf8("สะสมพลัง!"), QColor(255, 80, 60));
            showMessage(QString::fromUtf8("กูกำลังสะสมพลัง! ถอยหรือเตรียมรับ"));
            m.time += 1.0f;
            return true;
        }
        break;
    case MOB_DM300:
        if (m.HP * 3 < m.HT && ++m.bossT >= 5) {
            m.bossT = 0;
            m.HP = qMin(m.HT, m.HP + m.HT / 20);
            addFloat(m.pos, QString::fromUtf8("ซ่อมตัวเอง"), QColor(120, 255, 120));
        }
        break;
    case MOB_KING:
        if (m.state == MS_HUNTING && sees && ++m.bossT >= 6) {
            m.bossT = 0;
            if (countMobs(MOB_UNDEAD) < 4) {
                int c = freeCellNear(m.pos, 1, 2);
                if (c >= 0) {
                    m.time += 1.0f;
                    showMessage(QString::fromUtf8("ราชาคนแคระเรียกอันเดดขึ้นมา!"));
                    spawnMobAt(MOB_UNDEAD, c);   // m is stale from here
                    return true;
                }
            }
        }
        break;
    case MOB_YOG:
        return yogAct(m);
    }
    return false;
}

bool GameView::yogAct(Mob& m)
{
    bool awake = fov[m.pos] && invisT <= 0;
    m.time += 1.0f;
    if (m.state != MS_HUNTING) {
        if (!awake)
            return true;
        m.state = MS_HUNTING;
        showMessage(QString::fromUtf8("ยอก-ดเซวาตื่นแล้ว!"));
    }
    if (!m.bossF) {                        // first sight: the two fists
        m.bossF = 1;
        int pos = m.pos;
        showMessage(QString::fromUtf8("กำปั้นสองข้างพุ่งออกมาจากยอก!"));
        int c1 = freeCellNear(pos, 1, 3);
        if (c1 >= 0) spawnMobAt(MOB_FIST_BURN, c1);
        int c2 = freeCellNear(pos, 1, 3);
        if (c2 >= 0) spawnMobAt(MOB_FIST_ROT, c2);
        return true;
    }
    if (++m.bossT >= 9) {
        m.bossT = 0;
        if (countMobs(MOB_LARVA) < 4) {
            int c = freeCellNear(m.pos, 2, 5);
            if (c >= 0)
                spawnMobAt(MOB_LARVA, c);  // m is stale from here
        }
    }
    return true;
}

// after a boss took a hit and lived
void GameView::bossDamaged(Mob& m)
{
    if (m.type == MOB_TENGU && Random::Int(3) == 0) {          // blinks away
        int c = -1;                       // Tengu.jump: only to a cell the hero can see
        for (int tries = 0; tries < 30 && c < 0; tries++) {
            int t = freeCellNear(hero.cell(), 3, 7);
            if (t >= 0 && fov[t])
                c = t;
        }
        if (c >= 0) {
            m.pos = m.fromPos = c;
            m.moveT = 1.0f;
            addFloat(c, QString::fromUtf8("วูบ!"), QColor(200, 200, 255));
        }
    } else if (m.type == MOB_DM300 && Random::Int(4) == 0) {   // leaks toxic gas
        seedBlob(CLOUD_TOXIC, m.pos, 30);
    }
}

void GameView::winGame()
{
    dead = won = true;
    deleteSave();
    deathT = 0.0f;
    exploring = autoFight = false;
    targetCell = attackTarget = -1;
    showMessage(QString::fromUtf8("คุณพิชิตดันเจี้ยนได้แล้ว!"));
}

void GameView::drawZaps(QPainter& p, int cx0, int cy0)
{
    for (int i = 0; i < zaps.size(); i++) {
        const Zap& z = zaps[i];
        QColor c = z.color;
        c.setAlpha((int)(255 * qMin(1.0f, z.t / 0.2f)));
        p.setPen(QPen(c, 3));
        int ax = (z.from % Level::WIDTH) * TILE + TILE / 2 - cx0, ay = (z.from / Level::WIDTH) * TILE + TILE / 2 - cy0;
        int bx = (z.to % Level::WIDTH) * TILE + TILE / 2 - cx0, by = (z.to / Level::WIDTH) * TILE + TILE / 2 - cy0;
        p.drawLine(ax, ay, bx, by);
    }
    p.setPen(Qt::NoPen);
}
