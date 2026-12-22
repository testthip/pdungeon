// combat.cpp - M2: monsters, turns, combat, noise, auto-fight.
// Rules follow Pixel Dungeon (watabou, GPLv3): Char.attack/hit, Mob AI states,
// Hero level-up. Noise and auto-fight are ideas from Dungeon Crawl Stone Soup.
#include <cmath>
#include "gameview.h"
#include "terrain.h"
#include "pathfinder.h"
#include "rng.h"

#include <QPainter>

static const int HERO_ATK[] = { 13, 14, 15, 0 };
static const int HERO_DIE[] = { 8, 9, 10, 11, 12, 11 };
static const int HERO_IDLE2[] = { 0, 0, 0, 1, 0, 0, 1, 1 };
static const Anim heroAttackAnim = { HERO_ATK, 4, 15.0f, false };
static const Anim heroDieAnim = { HERO_DIE, 6, 20.0f, false };
static const Anim heroIdleAnim = { HERO_IDLE2, 8, 1.0f, true };

static const float MOB_STEP_TIME = 0.15f;

// Random.NormalIntRange: average of two rolls, more results near the middle
static int normalIntRange(int min, int max)
{
    return min + (int)((Random::Float() + Random::Float()) * (max - min + 1) / 2.0f);
}

static int distance(int a, int b)
{
    int dx = a % Level::WIDTH - b % Level::WIDTH;
    int dy = a / Level::WIDTH - b / Level::WIDTH;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    return dx > dy ? dx : dy;
}

static QString mobName(int type)
{
    return QString::fromUtf8(mobInfo(type).name);
}

// ------------------------------------------------------------------ game

void GameView::newGame()
{
    for (int i = 0; i < levels.size(); i++)
        delete levels[i];
    levels.fill(0, 27);
    mobsByDepth.clear();
    mobsByDepth.resize(27);
    heapsByDepth.clear();
    heapsByDepth.resize(27);
    bag.clear();
    gold = 0;
    weapon = Item(IK_SHORT_SWORD);
    armor = Item(IK_CLOTH_ARMOR);
    invOpen = false;
    invMode = 0;
    throwKind = -1;
    levitateT = mindT = invisT = heroParalyzeT = 0;
    clearBlobs();
    burnT = 0;
    pendThrow = false;
    hunger = starveAcc = turnAcc = 0.0f;
    poisonT = rootT = slowT = confuseT = 0;
    sunPos = earthPos = -1; sunHeal = earthArmor = 0;
    plantsByDepth.clear();
    plantsByDepth.resize(27);
    shopDepth = 2 + Random::Int(3);       // the bazaar: floor 2, 3 or 4
    vialPlaced = false;
    for (int i = 0; i < 12; i++)          // shuffle scroll runes
        scrollImage[i] = i < 8 ? 40 + i : 76 + i - 8;
    for (int i = 11; i > 0; i--) {
        int j = Random::Int(i + 1);
        int t = scrollImage[i]; scrollImage[i] = scrollImage[j]; scrollImage[j] = t;
    }
    invSel = -1;
    pickupCell = -1;
    for (int i = 0; i < 12; i++)          // shuffle potion colours
        potionImage[i] = 56 + i;
    for (int i = 11; i > 0; i--) {
        int j = Random::Int(i + 1);
        int t = potionImage[i]; potionImage[i] = potionImage[j]; potionImage[j] = t;
    }
    level = 0;

    heroHT = heroHP = 20;
    heroLvl = 1; heroExp = 0;
    heroAtk = 10; heroDef = 5; heroStr = 11;
    resetPerks();
    loadBones();
    heroBusyT = 0.0f;
    attackTarget = -1;
    autoFight = false;
    keySkel = keyIron = 0;
    dead = false; won = false;
    deathT = 0.0f;
    killerType = -1; deathDepth = 0; kills = 0; turns = 0;
    gameTime = 0.0f; regenAcc = 0.0f; respawnAcc = 0.0f;
    nextMobId = 1;
    fovDirty = false;
    floats.clear();
    hero.anim.restart(&heroIdleAnim);
    enterLevel(1, true);
    battleMode = false; battleT = battleDrop = 0.0f;
    openChoice(CHOOSE_MODE);              // mode, class, race, then a random trait
}

// RegularLevel.createMobs: 2 + depth % 5 + Random.Int(3) sleeping monsters,
// away from the stairs you arrive on
void GameView::spawnMobs()
{
    if (depth % 5 == 0 && depth <= 25) {  // boss floor: only the boss lives here
        spawnBoss();
        return;
    }
    QVector<Mob>& v = mobs();
    int n = 2 + depth % 5 + Random::Int(3);
    for (int k = 0; k < n; k++) {
        int cell = -1;
        for (int tries = 0; tries < 200; tries++) {
            int c = Random::Int(Level::LENGTH);
            if (!level->passable[c] || level->avoid[c] || level->secret[c])
                continue;
            if (c == level->entrance || c == level->exit || mobAt(c))
                continue;
            if (distance(c, level->entrance) < 7 || inShop(c))
                continue;
            cell = c;
            break;
        }
        if (cell < 0)
            continue;
        Mob m;
        m.id = nextMobId++;
        m.type = randomMobType(depth);
        m.pos = m.fromPos = cell;
        m.HT = m.HP = mobInfo(m.type).HT;
        m.state = MS_SLEEPING;
        m.time = gameTime + Random::Float();
        m.flip = Random::Int(2) == 0;
        m.anim.play(mobInfo(m.type).idle);
        v.append(m);
    }
}

Mob* GameView::mobAt(int cell)
{
    QVector<Mob>& v = mobs();
    for (int i = 0; i < v.size(); i++)
        if (v[i].alive && v[i].pos == cell)
            return &v[i];
    return 0;
}

Mob* GameView::mobById(int id)
{
    QVector<Mob>& v = mobs();
    for (int i = 0; i < v.size(); i++)
        if (v[i].id == id)
            return &v[i];
    return 0;
}

Mob* GameView::nearestVisibleEnemy()
{
    QVector<Mob>& v = mobs();
    Mob* best = 0;
    int bestD = 999;
    for (int i = 0; i < v.size(); i++) {
        if (!v[i].alive || !fov[v[i].pos])
            continue;
        int d = distance(v[i].pos, hero.cell());
        if (d < bestD) { bestD = d; best = &v[i]; }
    }
    return best;
}

int GameView::visibleEnemies()
{
    QVector<Mob>& v = mobs();
    int n = 0;
    for (int i = 0; i < v.size(); i++)
        if (v[i].alive && fov[v[i].pos])
            n++;
    return n;
}

void GameView::debugPutMobNextToHero(int type)
{
    static const int D[4] = { 1, -1, Level::WIDTH, -Level::WIDTH };
    for (int k = 0; k < 4; k++) {
        int c = hero.cell() + D[k];
        if (c < 0 || c >= Level::LENGTH || !level->passable[c] || mobAt(c))
            continue;
        Mob m;
        m.id = nextMobId++;
        m.type = type;
        m.pos = m.fromPos = c;
        m.HT = m.HP = mobInfo(type).HT;
        m.state = MS_SLEEPING;
        m.time = gameTime;
        m.anim.play(mobInfo(type).idle);
        mobs().append(m);
        checkNewEnemies(false);
        return;
    }
}

// ------------------------------------------------------------------ turns

// The hero did something that took 'time' turns: the world catches up.
void GameView::heroSpend(float time)
{
    if (dead)
        return;
    if (slowT > 0)
        time *= 2.0f;                     // Slow: everything takes twice as long
    gameTime += time;
    turns++;

    if (heroClass == 1 && wandCharges < 3) {    // the mage's wand recharges
        wandAcc += time;
        if (wandAcc >= 25.0f) {
            wandAcc = 0.0f;
            wandCharges++;
        }
    }

    // regeneration: 1 HP every 10 turns
    regenAcc += time;
    while (regenAcc >= regenTurns) {
        regenAcc -= regenTurns;
        if (heroHP < heroHT && hunger < 360.0f)   // no regeneration while starving
            heroHP++;
    }

    mobsAct();
    if (dead)
        return;
    allyTurn();
    cloudsTurn();
    if (dead)
        return;
    if (battleMode) hunger = 0.0f; else hungerTurn(time * hungerMul);   // Battle World: no hunger
    turnAcc += time;
    while (turnAcc >= 1.0f && !dead) {
        turnAcc -= 1.0f;
        statusTurn();
    }
    if (dead)
        return;
    buffsTurn(time);
    if (dead)
        return;
    subTurn(time);

    // the hero is held by paralytic gas or frost: the world keeps going
    while (heroParalyzeT > 0 && !dead) {
        heroParalyzeT--;
        gameTime += 1.0f;
        turns++;
        mobsAct();
        if (!dead) cloudsTurn();
        if (!dead) buffsTurn(1.0f);
    }
    if (dead)
        return;

    saveAcc += time;
    if (saveAcc >= 100.0f) {              // autosave every 100 turns
        saveAcc = 0.0f;
        saveGame();
    }

    // Level.respawner: every 50 turns a wandering monster comes in if the
    // floor has fewer than it should
    if (battleMode) battleTurn(time);
    respawnAcc += time;
    if (!battleMode && respawnAcc >= 50.0f) {
        respawnAcc = 0.0f;
        int alive = 0;
        QVector<Mob>& v = mobs();
        for (int i = 0; i < v.size(); i++)
            if (v[i].alive) alive++;
        int c = randomRespawnCell();
        if (alive < maxMobs() && c >= 0) {
            Mob m;
            m.id = nextMobId++;
            m.type = randomMobType(depth);
            m.pos = m.fromPos = c;
            m.HT = m.HP = mobInfo(m.type).HT;
            m.state = MS_WANDERING;
            m.target = randomDestination();
            m.time = gameTime + 1.0f;
            m.anim.play(mobInfo(m.type).idle);
            v.append(m);
        }
    }

    if (fovDirty) {
        fovDirty = false;
        updateFov();
    }
    checkNewEnemies(true);
}

void GameView::mobsAct()
{
    QVector<Mob>& v = mobs();
    ghoulRevive();
    for (int i = 0; i < v.size() && !dead; i++) {
        int guard = 0;
        while (v[i].alive && v[i].time <= gameTime && guard++ < 6 && !dead)
            mobAct(v[i]);
        if (v[i].time < gameTime - 2.0f)      // never fall far behind
            v[i].time = gameTime;
    }
}

// Mob.act: Sleeping / Wandering / Hunting
void GameView::mobAct(Mob& m)
{
    const MobInfo& mi = mobInfo(m.type);
    int heroPos = hero.cell();
    bool sees = fov[m.pos] && invisT <= 0;  // sight goes both ways; not when invisible
    int dist = distance(m.pos, heroPos);
    const int stealth = (levitateT > 0 ? 1 : 0) + stealthBonus + skLvl[SK_STEALTH] / 4;  // Hero.stealth()
    if (sees && m.state != MS_HUNTING && dist <= 8)
        useSkill(SK_STEALTH);              // sneaking about in its sight

    mobPoisonTick(m);
    if (!m.alive) {
        m.time += 1.0f;
        return;
    }
    if (m.confuseT > 0) {                   // dreamweed gas: stumbles about
        m.confuseT--;
        int x = m.pos % Level::WIDTH;
        int dx = Random::Int(3) - 1, dy = Random::Int(3) - 1, n = m.pos + dx + dy * Level::WIDTH;
        if ((dx || dy) && x + dx >= 0 && x + dx < Level::WIDTH && n >= 0 && n < Level::LENGTH
            && level->passable[n] && !mobAt(n)) {
            if (n == heroPos) mobAttack(m);
            else mobStepTo(m, n);
        }
        m.time += 1.0f;
        return;
    }
    if (m.paralyzeT > 0) {                  // paralytic gas / frost
        m.paralyzeT--;
        m.time += 1.0f;
        return;
    }
    if (m.terrorT > 0) {                    // Terror: run away from the hero
        m.terrorT--;
        int best = -1, bestD = dist;
        int x = m.pos % Level::WIDTH;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int n = m.pos + dx + dy * Level::WIDTH, nx = x + dx;
                if ((dx == 0 && dy == 0) || nx < 0 || nx >= Level::WIDTH || n < 0 || n >= Level::LENGTH)
                    continue;
                if (!level->passable[n] || mobAt(n) || n == heroPos)
                    continue;
                int d = distance(n, heroPos);
                if (d > bestD) { bestD = d; best = n; }
            }
        if (best >= 0)
            mobStepTo(m, best);
        else if (dist <= 1)
            mobAttack(m);                   // cornered: it fights back
        m.time += 1.0f / mi.speed;
        return;
    }

    if (m.type == MOB_GHOUL && m.state != MS_SLEEPING && ghoulAct(m))
        return;                             // a partner was just born: m may be stale
    if (m.state == MS_HUNTING && sees) {
        if (m.type == MOB_NECRO && necroAct(m, sees, dist)) return;
        if (m.type == MOB_RIPPER && ripperAct(m, sees, dist)) return;
    } else if (m.type == MOB_NECRO && m.bossT > 0) {
        m.bossT = 0;                        // lost sight: the spell fizzles
    }
    if ((mi.flags & MF_ACT) && bossAct(m))   // boss tricks (may add monsters: m is stale after)
        return;

    switch (m.state) {
    case MS_SLEEPING:
        if (sees && Random::Int(dist + stealth) == 0) {
            m.state = MS_HUNTING;
            m.enemySeen = true;
            m.target = heroPos;
            m.alertT = 1.0f;
            showMessage(QString::fromUtf8("%1 ตื่นแล้ว!").arg(mobName(m.type)));
            interruptHero();
        }
        m.time += 1.0f;
        break;

    case MS_WANDERING:
        if (sees && (m.alerted || Random::Int(dist / 2 + stealth) == 0)) {
            m.state = MS_HUNTING;
            m.enemySeen = true;
            m.target = heroPos;
            m.alertT = 1.0f;
            m.time += 1.0f;
            break;
        }
        m.enemySeen = false;
        if (m.target < 0 || m.pos == m.target)
            m.target = randomDestination();
        if (!mobMoveToward(m, m.target)) {
            m.target = randomDestination();
            m.time += 1.0f;
        }
        break;

    case MS_HUNTING:
        m.enemySeen = sees;
        if (sees && mobWantsRanged(m, dist)) {   // Shaman, Warlock, Eye, Scorpio
            mobRanged(m);
            m.time += 1.0f;
            break;
        }
        if (sees && (dist <= 1 || (m.type == MOB_GNOLL_GUARD && dist == 2
                                   && clearShot(m.pos, heroPos, false) && clearShot(heroPos, m.pos, false)))) {
            mobAttack(m);                   // the guard's spear reaches two cells
            m.time += 1.0f;
            break;
        }
        if (sees)
            m.target = heroPos;
        if (m.target >= 0 && m.pos != m.target && mobMoveToward(m, m.target))
            break;
        if (sees) {                       // path blocked by another monster: wait
            m.time += 1.0f;
            break;
        }
        // lost the hero: go back to wandering
        m.state = MS_WANDERING;
        m.target = randomDestination();
        m.time += 1.0f;
        break;
    }
    m.alerted = false;
    (void)mi;
}

// Mob.getCloser: one step along a path that avoids other creatures
bool GameView::mobMoveToward(Mob& m, int to)
{
    if (to < 0)
        return false;
    QVector<Mob>& v = mobs();
    for (int i = 0; i < Level::LENGTH; i++)
        allowed[i] = level->passable[i];
    for (int i = 0; i < v.size(); i++)
        if (v[i].alive && v[i].id != m.id)
            allowed[v[i].pos] = false;
    allowed[hero.cell()] = false;
    allowed[to] = true;

    int next = PathFinder::getStep(m.pos, to, allowed);
    if (next < 0 || next == hero.cell() || mobAt(next))
        return false;
    mobStepTo(m, next);
    m.time += 1.0f / mobInfo(m.type).speed;
    return true;
}

void GameView::mobStepTo(Mob& m, int cell)
{
    if (m.type == MOB_GOO && level->bossKind() == 1 && level->bossLayout)
        sealStairs();                     // SewerBossLevel: the way up floods when Goo moves
    int old = m.pos;
    if (level->map[old] == Terrain::OPEN_DOOR && old != hero.cell()) {
        m.pos = cell;                     // so mobAt(old) is empty
        if (!mobAt(old)) {
            setCell(old, Terrain::DOOR);
            fovDirty = true;
        }
    }
    int ox = old % Level::WIDTH, nx = cell % Level::WIDTH;
    if (nx != ox)
        m.flip = nx < ox;
    m.fromPos = old;
    m.pos = cell;
    m.moveT = 0.0f;
    m.anim.play(mobInfo(m.type).run);
    if (level->map[cell] == Terrain::DOOR) {
        setCell(cell, Terrain::OPEN_DOOR);
        playSound(SND_DOOR, 70);
        fovDirty = true;
    }
    if (mobInfo(m.type).flying)           // bats, swarms, eyes, elementals fly over
        return;
    if (level->map[cell] == Terrain::HIGH_GRASS) {   // monsters flatten grass too
        trample(cell);
        fovDirty = true;
    }
    pressPlant(cell, &m);
}

// ------------------------------------------------------------------ combat

// Char.hit: Random.Float(attackSkill) >= Random.Float(defenseSkill)
void GameView::mobAttack(Mob& m)
{
    const MobInfo& mi = mobInfo(m.type);
    int hx = hero.x, mx = m.pos % Level::WIDTH;
    if (hx != mx)
        m.flip = hx < mx;
    m.anim.restart(mi.attackAnim);

    if (parryArmed && subParry(m))
        return;
    if (Random::Float((float)mi.attack) >= Random::Float((float)heroDefenseSkill())) {
        int dmg = mobDamageRoll(m) - Random::IntRange(0, heroDR());
        if (dmg < 0) dmg = 0;
        dmg = mobHitSpecial(m, dmg);
        if (isArmor(armor.kind))
            useSkill(SK_ARMOUR, 2);
        damageHero(dmg, m.type);
    } else {
        useSkill(SK_DODGE, 2);
        addFloat(hero.cell(), QString::fromUtf8("หลบ"), QColor(200, 220, 255));
    }
    if (m.type == MOB_GOO)
        m.bossF = 0;                       // the pumped-up blow is spent
}

void GameView::heroAttack(Mob& m)
{
    const MobInfo& mi = mobInfo(m.type);
    int mx = m.pos % Level::WIDTH;
    if (mx != hero.x)
        hero.flip = mx < hero.x;
    hero.anim.restart(&heroAttackAnim);
    float delay = heroAttackDelay();
    useSkill(weaponSkill(), 2);
    useSkill(SK_FIGHT);
    heroBusyT = 0.27f * (delay < 1.0f ? delay * 1.4f : 1.0f);

    // a monster that has not noticed the hero cannot dodge (Mob.defenseSkill),
    // nor can a frozen, paralysed or terrified one
    bool helpless = m.state == MS_SLEEPING || !m.enemySeen || m.paralyzeT > 0;
    int def = helpless ? 0 : mi.defense;
    if (def == 0 || Random::Float((float)heroAttackSkill()) >= Random::Float((float)def)) {
        int dmg = heroDamageRoll();
        if (critChance > 0 && Random::Int(100) < critChance) {
            dmg *= 2;
            addFloat(m.pos, QString::fromUtf8("จุดตาย!"), QColor(255, 200, 60));
        }
        dmg = subMeleeDamage(m, dmg, helpless);
        dmg -= Random::IntRange(0, mi.dr);
        if (dmg < 0) dmg = 0;
        int hitId = m.id;
        damageMob(m, dmg);
        playSound(SND_HIT);
        subAfterHit(hitId, dmg);
    } else {
        playSound(SND_MISS);
        addFloat(m.pos, QString::fromUtf8("หลบ"), QColor(200, 220, 255));
        if (m.state != MS_HUNTING) {
            m.state = MS_HUNTING;
            m.target = hero.cell();
            m.enemySeen = true;
        }
    }
    makeNoise(hero.cell(), 4);            // fighting is loud
    if (invisT > 0) {                     // attacking breaks invisibility
        invisT = 0;
        showMessage(QString::fromUtf8("ร่างกายกลับมามองเห็นได้"));
    }
    heroSpend(delay);
}

// ------------------------------------------------------------------ hero numbers

static float powf_(float b, int e)
{
    float r = 1.0f;
    for (int i = 0; i < e; i++) r *= b;
    return r;
}

// Hero.attackSkill * MeleeWeapon.acuracyFactor: heavy weapons miss more
// skills: fighting +1 per 3 levels, the weapon's skill +1 per 2 levels
int GameView::heroAttackSkill() const
{
    float atk = heroAtk + skLvl[SK_FIGHT] / 3 + skLvl[weaponSkill()] / 2;
    if (!isWeapon(weapon.kind))
        return (int)atk;
    int enc = weapon.strReq() - heroStr;
    float acu = itemInfo(weapon.kind).acu;
    if (enc > 0) acu /= powf_(1.5f, enc);
    return (int)(atk * acu);
}

// Hero.defenseSkill: heavy armor makes you slow to dodge
int GameView::heroDefenseSkill() const
{
    int d = heroDef + skLvl[SK_DODGE] / 2 + godDefBonus() + subDefBonus();
    if (isArmor(armor.kind)) {
        int enc = armor.strReq() - heroStr - skLvl[SK_ARMOUR] / 5;   // armour skill: carry it better
        if (enc > 0)
            d = (int)(d / powf_(1.5f, enc));
    }
    if (heroClass == 2 && isArmor(armor.kind) && itemInfo(armor.kind).tier <= 2)
        d += 2;                           // rogues dodge well in light armor
    if (heroParalyzeT > 0)
        d /= 2;
    return d;
}

int GameView::heroDR() const
{
    return (isArmor(armor.kind) ? armor.armorDR() + skLvl[SK_ARMOUR] / 3 : 0) + bonusDR + subDRBonus();
}

// MeleeWeapon.speedFactor: DLY * 1.2^enc
float GameView::heroAttackDelay() const
{
    if (!isWeapon(weapon.kind))
        return 1.0f;
    float d = itemInfo(weapon.kind).dly;
    int enc = weapon.strReq() - heroStr;
    if (enc > 0) d *= powf_(1.2f, enc);
    float sk = 1.0f - 0.015f * skLvl[weaponSkill()];      // skill: faster swings
    return d * (sk < 0.7f ? 0.7f : sk);
}

// Weapon.damageRoll + bonus for extra strength; bare hands 1..STR-9
int GameView::heroDamageRoll() const
{
    if (!isWeapon(weapon.kind))
        return (heroStr > 10 ? Random::IntRange(1, heroStr - 9) : 1) + bonusDmg + skLvl[SK_UNARMED] / 2 + godDmgBonus();
    int mn = weapon.minDamage(), mx = weapon.maxDamage();
    if (mn < 0) mn = 0;
    if (mx < mn) mx = mn;
    int dmg = normalIntRange(mn, mx);
    int exStr = heroStr - weapon.strReq();
    if (exStr > 0)
        dmg += Random::IntRange(0, exStr);
    int skillDmg = weaponSkill() == SK_UNARMED ? skLvl[SK_UNARMED] / 2 : skLvl[weaponSkill()] / 3;
    return dmg + bonusDmg + skillDmg + godDmgBonus();
}

void GameView::damageHero(int dmg, int killer)
{
    if (godMode)
        return;
    if (earthArmor > 0 && hero.cell() == earthPos && dmg > 0) {   // Earthroot.Armor
        int a = qMin(dmg, earthArmor);
        earthArmor -= a;
        dmg -= a;
        if (earthArmor <= 0) earthPos = -1;
    }
    dmg = subDamageHero(dmg);
    heroHP -= dmg;
    if (dmg > 0) playSound(SND_HIT, 70);
    addFloat(hero.cell(), QString::number(dmg), QColor(255, 80, 60));
    interruptHero();
    if (heroHP <= 0) {
        heroHP = 0;
        heroDie(killer);
    } else if (autoFight && heroHP * 3 < heroHT) {
        autoFight = false;
        showMessage(QString::fromUtf8("เลือดเหลือน้อย! หยุดสู้อัตโนมัติ"));
    }
}

void GameView::damageMob(Mob& m, int dmg)
{
    if (m.type == MOB_YOG) {               // the fists shield Yog: half damage each
        int f = fistsAlive();
        if (f > 0) { dmg >>= f; if (dmg < 1) dmg = 1; }
    }
    if ((m.type == MOB_SLIME || m.type == MOB_CAUSTIC) && dmg >= 5)      // Slime: big hits are compressed (5->5, 10->7, 25->10)
        dmg = 4 + (int)((sqrt(8.0 * (dmg - 4) + 1) - 1) / 2);
    if (m.type == MOB_SWARM && m.HP - dmg > 0) {
        int id = m.id;
        swarmSplit(m, dmg);                // may grow the list: find it again
        Mob* again = 0;
        QVector<Mob>& v = mobs();
        for (int i = 0; i < v.size(); i++)
            if (v[i].id == id) again = &v[i];
        if (!again) return;
        Mob& mm = *again;
        mm.HP -= dmg;
        addFloat(mm.pos, QString::number(dmg), QColor(255, 200, 60));
        mm.state = MS_HUNTING;
        mm.target = hero.cell();
        mm.enemySeen = true;
        return;
    }
    m.HP -= dmg;
    addFloat(m.pos, QString::number(dmg), QColor(255, 200, 60));
    if (m.HP <= 0) {
        killMob(m);
        return;
    }
    // Mob.damage: being hit always wakes it up and makes it fight back
    m.state = MS_HUNTING;
    m.target = hero.cell();
    m.enemySeen = true;
    if (m.alertT <= 0.0f) m.alertT = 0.8f;
    bossDamaged(m);
}

void GameView::killMob(Mob& m)
{
    if (m.type == MOB_GHOUL && ghoulGoDown(m))
        return;
    const MobInfo& mi = mobInfo(m.type);
    m.alive = false;
    m.HP = 0;
    m.dieT = 1.0f;
    m.anim.restart(mi.die);
    kills++;
    if (m.id == questMobId && questState[1] == 1) {
        questState[1] = 2;
        showMessage(QString::fromUtf8("ปูยักษ์ตายแล้ว! กลับไปหาผี"));
    }
    gainPiety(god == 2 ? 1 + Random::Int(3) : 2);
    if (attackTarget == m.id)
        attackTarget = -1;
    showMessage(QString::fromUtf8("%1 ตายแล้ว").arg(mobName(m.type)));
    mobDeathSpecial(m);
    if (heroLvl <= mi.maxLvl)
        gainExp(mi.exp);
    makeNoise(m.pos, 2);
    // Mob.loot: gnolls carry gold (50%), crabs mystery meat (16.7%)
    if (m.type == MOB_GNOLL && Random::Float() < 0.5f)
        dropItem(m.pos, Item(IK_GOLD, randomGold(depth)));
    else if ((m.type == MOB_CRAB && Random::Float() < 0.167f) || (m.type == MOB_HERMIT && Random::Float() < 0.5f))
        dropItem(m.pos, Item(IK_MEAT));
}

// Hero.earnExp / maxExp = 5 + lvl * 5
void GameView::gainExp(int exp)
{
    exp = (int)(exp * expMul + 0.5f);
    if (exp < 1) exp = 1;
    heroExp += exp;
    addFloat(hero.cell(), QString("+%1 EXP").arg(exp), QColor(255, 255, 120));
    bool up = false;
    while (heroExp >= heroMaxExp()) {
        heroExp -= heroMaxExp();
        heroLvl++;
        heroHT += 5;
        heroHP += 5;
        heroAtk++;
        heroDef++;
        if (battleMode) vsPending++;
        up = true;
    }
    if (up) playSound(SND_LEVELUP);
    trainSkills(exp);
    if (heroLvl >= 3 && !godOffered && god == 0) {     // the gods take notice at level 3
        godOffered = true;
        openChoice(CHOOSE_GOD);
    }
    if (up)
        showMessage(QString::fromUtf8("เลเวลอัป! ตอนนี้เลเวล %1 · เลือดสูงสุด %2").arg(heroLvl).arg(heroHT));
}

void GameView::heroDie(int killer)
{
    if (tryRevive())
        return;
    dead = true;
    playSound(SND_DEATH);
    deleteSave();                         // permadeath
    leaveBones();
    deathT = 0.0f;
    killerType = killer;
    deathDepth = depth;
    exploring = false;
    autoFight = false;
    targetCell = -1;
    attackTarget = -1;
    hero.anim.restart(&heroDieAnim);
}

void GameView::interruptHero()
{
    if (exploring) {
        exploring = false;
        showMessage(QString::fromUtf8("ถูกขัดจังหวะ · มีศัตรู!"));
    }
    targetCell = -1;
    if (!autoFight)
        attackTarget = -1;
}

// Noise: sleeping monsters nearby may wake up and come to look;
// wandering ones walk to where the sound came from
void GameView::makeNoise(int cell, int radius)
{
    QVector<Mob>& v = mobs();
    for (int i = 0; i < v.size(); i++) {
        Mob& m = v[i];
        if (!m.alive || m.state == MS_HUNTING || distance(m.pos, cell) > radius)
            continue;
        if (m.state == MS_SLEEPING) {
            if (Random::Int(2) != 0)
                continue;
            m.state = MS_WANDERING;
            if (fov[m.pos])
                addFloat(m.pos, QString("?"), QColor(255, 255, 255));
        }
        m.target = cell;
        m.alerted = true;
    }
}

// A monster just came into view: stop walking on your own (DCSS rule)
void GameView::checkNewEnemies(bool canStop)
{
    QVector<Mob>& v = mobs();
    int newType = -1;
    for (int i = 0; i < v.size(); i++) {
        bool vis = v[i].alive && fov[v[i].pos];
        if (vis && !v[i].seen)
            newType = v[i].type;
        v[i].seen = vis;
    }
    if (newType >= 0)
        playSound(SND_ALERT, 60);
    if (newType < 0 || !canStop)
        return;
    if (exploring || (targetCell >= 0 && attackTarget < 0)) {
        exploring = false;
        targetCell = -1;
        showMessage(QString::fromUtf8("เห็น %1!").arg(mobName(newType)));
    }
}

// ------------------------------------------------------------------ hero actions

void GameView::toggleAutoFight()
{
    if (dead)
        return;
    if (autoFight) {
        autoFight = false;
        attackTarget = -1;
        targetCell = -1;
        showMessage(QString::fromUtf8("หยุดสู้"));
        return;
    }
    if (!nearestVisibleEnemy()) {
        showMessage(QString::fromUtf8("ไม่มีศัตรูในสายตา"));
        return;
    }
    if (heroHP * 3 < heroHT) {
        showMessage(QString::fromUtf8("เลือดน้อยเกินไป · แตะศัตรูเพื่อตีเองทีละครั้ง"));
        return;
    }
    if (exploring)
        exploring = false;
    autoFight = true;
    manualCam = false;
}

void GameView::autoFightStep()
{
    Mob* m = nearestVisibleEnemy();
    if (!m) {
        autoFight = false;
        attackTarget = -1;
        targetCell = -1;
        showMessage(QString::fromUtf8("ไม่มีศัตรูเหลือในสายตาแล้ว"));
        return;
    }
    attackTarget = m->id;
    targetCell = -1;
    int before = hero.cell();
    stepHero();
    // could not get closer and could not hit: give up
    if (!hero.moving() && heroBusyT <= 0.0f && hero.cell() == before) {
        autoFight = false;
        attackTarget = -1;
        showMessage(QString::fromUtf8("เข้าไม่ถึงศัตรู"));
    }
}

void GameView::heroNextAction()
{
    if (dead || heroBusyT > 0.0f || hero.moving() || transT > 0.0f)
        return;
    if (autoFight)
        autoFightStep();
    else if (attackTarget >= 0 || targetCell >= 0 || exploring)
        stepHero();
}

int GameView::randomDestination()
{
    for (int tries = 0; tries < 50; tries++) {
        int c = Random::Int(Level::LENGTH);
        if (level->passable[c] && !level->avoid[c])
            return c;
    }
    return -1;
}

int GameView::randomRespawnCell()
{
    if (level->bossLayout)
        return -1;                        // boss floors: nothing comes in
    for (int tries = 0; tries < 100; tries++) {
        int c = Random::Int(Level::LENGTH);
        if (level->passable[c] && !level->avoid[c] && !fov[c] && !mobAt(c)
            && c != hero.cell() && distance(c, hero.cell()) > 6)
            return c;
    }
    return -1;
}

// ------------------------------------------------------------------ drawing

void GameView::addFloat(int cell, const QString& s, const QColor& c)
{
    FloatText f;
    f.x = (cell % Level::WIDTH + 0.5f) * TILE;
    f.y = (cell / Level::WIDTH) * TILE;
    f.s = s;
    f.c = c;
    f.t = 1.0f;
    // several numbers on one cell: put them a bit higher
    for (int i = 0; i < floats.size(); i++)
        if (floats[i].t > 0.7f && qAbs(floats[i].x - f.x) < 1.0f)
            f.y -= 12;
    floats.append(f);
}

void GameView::drawMobs(QPainter& p, int cx0, int cy0)
{
    QVector<Mob>& v = mobs();
    QFont f = font();
    f.setPixelSize(14);
    f.setBold(true);
    p.setFont(f);
    for (int i = 0; i < v.size(); i++) {
        const Mob& m = v[i];
        bool sensed = heroClass == 3 && m.alive && qMax(qAbs(m.pos % Level::WIDTH - hero.x),
                                                     qAbs(m.pos / Level::WIDTH - hero.y)) <= 2;   // huntress senses
        if (!fov[m.pos] && !(m.moveT < 1.0f && fov[m.fromPos]) && mindT <= 0 && !sensed)
            continue;
        const Sheet& sh = mobSheets[m.type];
        float t = m.moveT;
        float fx = m.fromPos % Level::WIDTH, fy = m.fromPos / Level::WIDTH;
        float cx = fx + (m.pos % Level::WIDTH - fx) * t;
        float cy = fy + (m.pos / Level::WIDTH - fy) * t;
        int px = (int)((cx + 0.5f) * TILE - sh.frameW() * 0.5f) - cx0;
        int py = (int)((cy + 1.0f) * TILE - sh.frameH()) - cy0;
        if (!m.alive)
            p.setOpacity(m.dieT > 0.5f ? 1.0f : m.dieT * 2.0f);
        sh.draw(p, px, py, m.anim.frame(), m.flip);
        p.setOpacity(1.0f);
        if (!m.alive)
            continue;

        int midX = (int)((cx + 0.5f) * TILE) - cx0;
        int top = (int)(cy * TILE) - cy0;
        // health bar for hurt monsters
        if (m.HP < m.HT) {
            int w = 24;
            p.fillRect(midX - w / 2, top - 2, w, 4, QColor(60, 0, 0));
            p.fillRect(midX - w / 2, top - 2, w * m.HP / m.HT, 4, QColor(230, 40, 40));
        }
        // sleeping: z, just noticed you: !
        if (m.state == MS_SLEEPING) {
            p.setPen(QColor(180, 200, 255));
            p.drawText(midX + 6, top + 4, QString("z"));
        } else if (m.alertT > 0.0f) {
            p.setPen(QColor(255, 60, 40));
            p.drawText(midX - 3, top - 4, QString("!"));
        }
    }
}

void GameView::drawFloats(QPainter& p, int cx0, int cy0)
{
    if (floats.isEmpty())
        return;
    for (int i = 0; i < floats.size(); i++) {
        const FloatText& ft = floats[i];
        float rise = (1.0f - ft.t) * 22.0f;
        int x = (int)ft.x - cx0, y = (int)(ft.y - rise) - cy0;
        p.setOpacity(ft.t > 0.4f ? 1.0f : ft.t / 0.4f);
        p.drawPixmap(x - 40, y - 16, textPixmap(ft.s, ft.c, 82, 20, 15, true, Qt::AlignCenter, true));
    }
    p.setOpacity(1.0f);
}

// Shape the strings a fight needs ahead of time, two per frame, so the first
// sight of an enemy does not stall the N8 on Thai text layout.
void GameView::warmText()
{
    if (!assetsOk || width() < 100)
        return;
    if (warmStep >= MOB_TYPES + 12)
        warmChoiceCards();
    const int total = MOB_TYPES + 12;
    for (int k = 0; k < 2 && warmStep < total; k++, warmStep++) {
        int s = warmStep;
        QRect mr(0, 0, width(), 26);
        if (s < MOB_TYPES) {
            QColor col(255, 255, 140);
            textPixmap(QString::fromUtf8("เห็น %1!").arg(mobName(s)), col, mr.width(), mr.height(), 15, false,
                       Qt::AlignCenter, false);
        } else {
            int n = s - MOB_TYPES;
            const int bw = 92, bh = 52;
            if (n < 6)
                textPixmap(QString::fromUtf8("สู้ (%1)").arg(n + 1), Qt::white, bw, bh, 18, true, Qt::AlignCenter, false);
            else if (n == 6)
                textPixmap(QString::fromUtf8("หยุดสู้"), Qt::white, bw, bh, 18, true, Qt::AlignCenter, false);
            else if (n == 7)
                textPixmap(QString::fromUtf8("สู้"), QColor(150, 150, 150), bw, bh, 18, true, Qt::AlignCenter, false);
            else {
                static const char* F[4] = { "หลบ", "จุดตาย!", "คลั่ง!", "วูบ!" };
                textPixmap(QString::fromUtf8(F[n - 8]), n == 8 ? QColor(200, 220, 255) : QColor(255, 200, 60), 82, 20,
                           15, true, Qt::AlignCenter, true);
            }
        }
    }
}

void GameView::drawDeath(QPainter& p)
{
    int a = (int)(deathT * 200);
    if (a > 190) a = 190;
    p.fillRect(rect(), QColor(40, 0, 0, a));
    if (deathT < 0.8f)
        return;
    QString who;
    killerText(who);
    if (won) {
        drawCachedText(p, 7, QRect(0, height() / 2 - 70, width(), 50), QString::fromUtf8("ชัยชนะ!"),
                       QColor(255, 220, 90), 40, true, Qt::AlignCenter);
        QString w = QString::fromUtf8("%1 ผ่านครบ %2 ชั้น · เลเวล %3 · ฆ่าไป %4 ตัว · %5 เทิร์น")
            .arg(raceName(race) + (trait >= 0 ? QString::fromUtf8("·") + traitName(trait) : QString()))
            .arg(MAX_DEPTH).arg(heroLvl).arg(kills).arg(turns);
        drawCachedText(p, 8, QRect(0, height() / 2 - 10, width(), 30), w, Qt::white, 17, false, Qt::AlignCenter);
        if (deathT > 1.5f)
            drawCachedText(p, 9, QRect(0, height() / 2 + 40, width(), 30), QString::fromUtf8("แตะจอเพื่อเริ่มใหม่"),
                           QColor(255, 230, 160), 18, true, Qt::AlignCenter);
        return;
    }
    drawCachedText(p, 7, QRect(0, height() / 2 - 70, width(), 50), QString::fromUtf8("คุณตายแล้ว"),
                   QColor(255, 90, 70), 36, true, Qt::AlignCenter);
    QString info = QString::fromUtf8("%1 ตายที่ชั้น %2 เพราะ%3 · เลเวล %4 · ฆ่าไป %5 ตัว · %6 เทิร์น")
        .arg(raceName(race) + (trait >= 0 ? QString::fromUtf8("·") + traitName(trait) : QString()))
        .arg(deathDepth).arg(who).arg(heroLvl).arg(kills).arg(turns);
    drawCachedText(p, 8, QRect(0, height() / 2 - 10, width(), 30), info, Qt::white, 17, false, Qt::AlignCenter);
    if (deathT > 1.5f)
        drawCachedText(p, 9, QRect(0, height() / 2 + 40, width(), 30), QString::fromUtf8("แตะจอเพื่อเริ่มใหม่"),
                       QColor(255, 230, 160), 18, true, Qt::AlignCenter);
}

// the thrown weapon arrives: roll to hit like melee, then it drops where it fell
static int cheb8(int a, int b)
{
    return qMax(qAbs(a % Level::WIDTH - b % Level::WIDTH), qAbs(a / Level::WIDTH - b / Level::WIDTH));
}

void GameView::missileLand(int cell, int kind)
{
    const MissileInfo& mi = missileInfo(kind);
    Mob* m = mobAt(cell);
    bool broke = false;
    if (m && m->alive) {
        const MobInfo& mob = mobInfo(m->type);
        bool helpless = m->state == MS_SLEEPING || !m->enemySeen || m->paralyzeT > 0;
        int def = helpless || (subClass == 7 && cheb8(cell, hero.cell()) > 1 && !m->enemySeen) ? 0 : mob.defense;
        float acc = (float)heroAttackSkill();
        if (heroStr < mi.str)                       // too heavy: aim suffers
            for (int i = heroStr; i < mi.str; i++) acc *= 0.85f;
        if (def == 0 || Random::Float(acc) >= Random::Float((float)def)) {
            int dmg = Random::IntRange(mi.mn, mi.mx) + skLvl[SK_THROW] / 3;
            useSkill(SK_THROW, 2);
            if (heroStr > mi.str)
                dmg += Random::IntRange(0, heroStr - mi.str);     // excess strength
            if (helpless)
                dmg += dmg / 2;                                   // a sneak shot
            if (!(subClass == 7 && cheb8(cell, hero.cell()) > 1))     // Sniper: shots from afar ignore armour
                dmg -= Random::IntRange(0, mob.dr);
            if (dmg < 0) dmg = 0;
            damageMob(*m, dmg);
            playSound(SND_HIT);
            if (kind == IK_INCENDIARY_DART) {
                if (m->alive) igniteMob(*m);
            } else {
                broke = Random::Int(100) < mi.breakPct;
            }
        } else {
            playSound(SND_MISS);
            addFloat(cell, QString::fromUtf8("หลบ"), QColor(200, 220, 255));
            if (m->state != MS_HUNTING) {
                m->state = MS_HUNTING;
                m->target = hero.cell();
                m->enemySeen = true;
            }
        }
        makeNoise(hero.cell(), 3);
    }
    if (kind == IK_INCENDIARY_DART) {                 // it bursts into flame where it lands
        seedBlob(CLOUD_FLAME, cell, 4);
        return;
    }
    if (!broke && !level->pit[cell] && level->map[cell] != Terrain::CHASM)
        dropItem(cell, Item(kind, 1));
    else if (broke)
        showMessage(QString::fromUtf8("%1หักเสียแล้ว").arg(QString::fromUtf8(itemInfo(kind).name)));
}

// the HUD button: throw the first thrown weapon at the nearest visible enemy
void GameView::quickThrow()
{
    if (dead || hero.moving() || heroBusyT > 0.0f || pendThrow)
        return;
    Mob* m = nearestVisibleEnemy();
    if (!m) {
        showMessage(QString::fromUtf8("ไม่มีศัตรูในสายตา"));
        return;
    }
    int dist = qMax(qAbs(m->pos % Level::WIDTH - hero.x), qAbs(m->pos / Level::WIDTH - hero.y));
    if (dist > 8) {
        showMessage(QString::fromUtf8("ไกลเกินไป"));
        return;
    }
    for (int i = 0; i < bag.size(); i++)
        if (isMissile(bag[i].kind)) {
            autoFight = false;
            throwAt(m->pos, bag[i].kind);
            return;
        }
}

// throw the aimed potion: it flies until it hits a creature or a wall
void GameView::throwAt(int cell, int kind)
{
    int slot = -1;
    for (int i = 0; i < bag.size(); i++)
        if (bag[i].kind == kind) { slot = i; break; }
    if (slot < 0)
        return;
    if (--bag[slot].quantity <= 0)
        bag.removeAt(slot);
    int land = throwLanding(cell);
    int mx = land % Level::WIDTH;
    if (mx != hero.x)
        hero.flip = mx < hero.x;
    hero.anim.restart(&heroAttackAnim);
    heroBusyT = 0.27f;
    showMessage(QString::fromUtf8("ปา %1").arg(QString::fromUtf8(itemInfo(kind).name)));
    pendThrow = true; pendLand = land; pendKind = kind; pendT = 0.32f;
    heroBusyT = 0.34f;
}
