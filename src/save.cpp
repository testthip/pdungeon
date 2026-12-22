// save.cpp - M4: save and load the whole game (one slot, permadeath).
// The file starts with a magic word and a version number, so later
// versions can still read old saves (fields added later get defaults).
#include "gameview.h"
#include "terrain.h"

#include <QtCore/QFile>
#include <QtCore/QDir>
#include <QtCore/QDataStream>
#include <QtCore/QCoreApplication>

static const quint32 SAVE_MAGIC = 0x50444e38;   // "PDN8"
static const qint32 SAVE_VERSION = 14;   // 2: DCSS-style skills, 3: thief loot, 4: boss counters, 5: boss floors and keys

QString GameView::savePath()
{
#ifdef Q_OS_SYMBIAN
    // the application's private folder (C:\Private\<uid>\), always writable
    QString dir = QCoreApplication::applicationDirPath();
#else
    QString dir = QDir::homePath() + "/.pdungeon";
#endif
    QDir().mkpath(dir);
    return dir + "/game.sav";
}

// ------------------------------------------------------------------ helpers

static void writeItem(QDataStream& s, const Item& it)
{
    s << (qint32)it.kind << (qint32)it.quantity << (qint32)it.level << it.cursed << it.known;
}

static Item readItem(QDataStream& s)
{
    qint32 k, q, l;
    bool c, kn;
    s >> k >> q >> l >> c >> kn;
    Item it(k, q);
    it.level = l;
    it.cursed = c;
    it.known = kn;
    return it;
}

static void writeBools(QDataStream& s, const bool* b, int n)
{
    QByteArray a(n / 8 + 1, 0);
    for (int i = 0; i < n; i++)
        if (b[i]) a[i / 8] = a[i / 8] | (char)(1 << (i % 8));
    s << a;
}

static void readBools(QDataStream& s, bool* b, int n)
{
    QByteArray a;
    s >> a;
    for (int i = 0; i < n; i++)
        b[i] = i / 8 < a.size() && (a[i / 8] & (1 << (i % 8))) != 0;
}

// ------------------------------------------------------------------ save

bool GameView::saveGame()
{
    if (dead || !level)
        return false;
    QString path = savePath();
    QFile f(path + ".tmp");
    if (!f.open(QIODevice::WriteOnly))
        return false;
    QDataStream s(&f);
    s.setVersion(QDataStream::Qt_4_7);
    s << SAVE_MAGIC << SAVE_VERSION;

    // world
    s << (qint32)depth << gameTime << regenAcc << respawnAcc << turnAcc << hunger << starveAcc;
    s << (qint32)nextMobId << (qint32)kills << (qint32)turns << (qint32)shopDepth << vialPlaced << (qint32)keySkel << (qint32)keyIron
      << (qint32)heroClass << (qint32)wandCharges << wandAcc
      << (qint32)god << (qint32)piety << (qint32)godT << (qint32)godBuff << godOffered;
    s << (qint32)subClass << subOffer << (qint32)comboN << comboT << comboClobber << comboParry
      << ragePower << (qint32)rageState << (qint32)rageShield << (qint32)rageBuf << (qint32)rageRecover
      << (qint32)momStacks << (qint32)freerunT << (qint32)freerunCD << (qint32)prepT << (qint32)bmHits;
    s << (qint32)questState[1] << (qint32)questState[2] << (qint32)questState[3] << (qint32)questMobId
      << allyOn << (qint32)allyPos << (qint32)allyDepth;
    s << battleMode << battleT << battleDrop;
    for (int i = 0; i < GameView::VS_COUNT; i++) s << (qint32)vsLv[i];
    s << (qint32)vsPending;
    // hero
    s << (qint32)hero.cell() << hero.flip;
    s << (qint32)heroHP << (qint32)heroHT << (qint32)heroLvl << (qint32)heroExp
      << (qint32)heroAtk << (qint32)heroDef << (qint32)heroStr;
    s << (qint32)levitateT << (qint32)mindT << (qint32)invisT << (qint32)heroParalyzeT
      << (qint32)poisonT << (qint32)rootT << (qint32)slowT << (qint32)confuseT
      << (qint32)sunPos << (qint32)sunHeal << (qint32)earthPos << (qint32)earthArmor;
    // belongings
    s << (qint32)gold;
    writeItem(s, weapon);
    writeItem(s, armor);
    s << (qint32)bag.size();
    for (int i = 0; i < bag.size(); i++)
        writeItem(s, bag[i]);
    for (int i = 0; i < 12; i++)
        s << (qint32)potionImage[i] << (qint32)scrollImage[i];
    // race, trait, skills and what they add up to
    s << (qint32)race << (qint32)trait << (qint32)SK_COUNT << autoTrain;
    for (int i = 0; i < SK_COUNT; i++)
        s << (qint32)skLvl[i] << (qint32)skXP[i] << (qint32)skState[i] << (qint32)skUse[i];
    s << (qint32)bonusDmg << (qint32)bonusDR << (qint32)critChance << (qint32)stealthBonus << (qint32)extraItems
      << hungerMul << expMul << goldMul << regenTurns;
    s << (qint32)choiceMode << (qint32)choiceOpts.size();
    for (int i = 0; i < choiceOpts.size(); i++)
        s << (qint32)choiceOpts[i];

    // floors
    for (int d = 1; d < levels.size(); d++) {
        Level* L = levels[d];
        s << (L != 0);
        if (!L)
            continue;
        s << (qint32)L->depth << (qint32)L->feeling << (qint32)L->entrance << (qint32)L->exit
          << (qint32)L->vault << (qint32)L->vaultLeft << (qint32)L->vaultTop
          << (qint32)L->vaultRight << (qint32)L->vaultBottom
          << L->wantShop << (qint32)L->shopKeeper << (qint32)L->shopLeft << (qint32)L->shopTop
          << (qint32)L->shopRight << (qint32)L->shopBottom;
        QByteArray m(Level::LENGTH, 0);
        for (int i = 0; i < Level::LENGTH; i++)
            m[i] = (char)L->map[i];
        s << m;
        writeBools(s, L->visited, Level::LENGTH);
        writeBools(s, L->mapped, Level::LENGTH);
        s << L->bossLayout << (qint32)L->bossState << (qint32)L->arenaDoor << (qint32)L->bossL << (qint32)L->bossT
          << (qint32)L->bossR << (qint32)L->bossB << (qint32)L->homeL << (qint32)L->homeT << (qint32)L->homeR
          << (qint32)L->homeB << (qint32)L->ironKeyCell << (qint32)L->altar
          << (qint32)L->npc << (qint32)L->npcKind;

        const QVector<Mob>& mv = mobsByDepth[d];
        qint32 alive = 0;
        for (int i = 0; i < mv.size(); i++)
            if (mv[i].alive || mv[i].down) alive++;
        s << alive;
        for (int i = 0; i < mv.size(); i++) {
            const Mob& o = mv[i];
            if (!o.alive && !o.down)
                continue;
            s << (qint32)o.id << (qint32)o.type << (qint32)o.pos << o.flip << (qint32)o.HP << (qint32)o.HT
              << (qint32)o.state << (qint32)o.target << o.time << o.alerted << o.enemySeen
              << (qint32)o.paralyzeT << (qint32)o.terrorT << (qint32)o.poisonT << (qint32)o.confuseT;
            s << (qint32)o.bossT << (qint32)o.bossF << (qint32)o.down << (float)(o.reviveT - gameTime);
            s << (o.loot.kind >= 0);
            if (o.loot.kind >= 0)
                writeItem(s, o.loot);
        }
        const QList<Heap>& hs = heapsByDepth[d];
        s << (qint32)hs.size();
        for (int i = 0; i < hs.size(); i++) {
            s << (qint32)hs[i].pos << hs[i].seen << (qint32)hs[i].price << (qint32)hs[i].bones
              << (qint32)hs[i].items.size();
            for (int k = 0; k < hs[i].items.size(); k++)
                writeItem(s, hs[i].items[k]);
        }
        const QList<PlantSpot>& ps = plantsByDepth[d];
        s << (qint32)ps.size();
        for (int i = 0; i < ps.size(); i++)
            s << (qint32)ps[i].pos << (qint32)ps[i].type;
    }
    // gas and fire on the current floor
    for (int b = 0; b < BLOB_COUNT; b++) {
        qint32 n = 0;
        for (int i = 0; i < Level::LENGTH; i++) if (blob[b][i] > 0) n++;
        s << n;
        for (int i = 0; i < Level::LENGTH; i++)
            if (blob[b][i] > 0)
                s << (qint32)i << (qint32)blob[b][i];
    }
    s << (qint32)burnT;
    s << SAVE_MAGIC;                      // end marker: the file is complete
    bool ok = s.status() == QDataStream::Ok;
    f.close();
    if (!ok) {
        QFile::remove(path + ".tmp");
        return false;
    }
    QFile::remove(path);
    return QFile::rename(path + ".tmp", path);
}

// ------------------------------------------------------------------ load

bool GameView::loadGame()
{
    QFile f(savePath());
    if (!f.open(QIODevice::ReadOnly))
        return false;
    QDataStream s(&f);
    s.setVersion(QDataStream::Qt_4_7);
    quint32 magic;
    qint32 version;
    s >> magic >> version;
    if (magic != SAVE_MAGIC || version < 2 || version > SAVE_VERSION)
        return false;

    qint32 d32, nm, ki, tu, sd;
    s >> d32 >> gameTime >> regenAcc >> respawnAcc >> turnAcc >> hunger >> starveAcc;
    s >> nm >> ki >> tu >> sd >> vialPlaced;
    keySkel = keyIron = 0;
    if (version >= 5) {
        qint32 ks, ki2;
        s >> ks >> ki2;
        keySkel = ks; keyIron = ki2;
    }
    heroClass = 0; wandCharges = 0; wandAcc = 0.0f;
    if (version >= 6) {
        qint32 hc, wc;
        s >> hc >> wc >> wandAcc;
        heroClass = hc < 0 || hc >= CLASS_COUNT ? 0 : hc; wandCharges = wc;
    }
    god = piety = godT = godBuff = 0; godOffered = false;
    if (version >= 7) {
        qint32 a1, a2, a3, a4;
        s >> a1 >> a2 >> a3 >> a4 >> godOffered;
        god = qBound(0, (int)a1, 8); piety = a2; godT = a3; godBuff = a4;
    }
    resetSub();
    if (version >= 10) {
        qint32 q[11];
        s >> q[0] >> subOffer >> q[1] >> comboT >> comboClobber >> comboParry
          >> ragePower >> q[2] >> q[3] >> q[4] >> q[5] >> q[6] >> q[7] >> q[8] >> q[9] >> q[10];
        subClass = qBound(0, (int)q[0], 8); comboN = q[1]; rageState = q[2]; rageShield = q[3]; rageBuf = q[4];
        rageRecover = q[5]; momStacks = q[6]; freerunT = q[7]; freerunCD = q[8]; prepT = q[9]; bmHits = q[10];
    }
    resetNpc();
    if (version >= 11) {
        qint32 r[6];
        s >> r[0] >> r[1] >> r[2] >> r[3] >> allyOn >> r[4] >> r[5];
        questState[1] = r[0]; questState[2] = r[1]; questState[3] = r[2]; questMobId = r[3];
        allyPos = allyFrom = r[4]; allyDepth = r[5];
    }
    battleMode = false; battleT = battleDrop = 0.0f;
    if (version >= 12)
        s >> battleMode >> battleT >> battleDrop;
    if (version >= 13) {
        qint32 q;
        for (int i = 0; i < VS_COUNT; i++) { s >> q; vsLv[i] = q; }
        s >> q; vsPending = q;
    }
    reloadHeroSheet();
    qint32 hc;
    bool hflip;
    s >> hc >> hflip;
    qint32 v[20];
    for (int i = 0; i < 7; i++) s >> v[i];
    heroHP = v[0]; heroHT = v[1]; heroLvl = v[2]; heroExp = v[3]; heroAtk = v[4]; heroDef = v[5]; heroStr = v[6];
    for (int i = 0; i < 12; i++) s >> v[i];
    levitateT = v[0]; mindT = v[1]; invisT = v[2]; heroParalyzeT = v[3];
    poisonT = v[4]; rootT = v[5]; slowT = v[6]; confuseT = v[7];
    sunPos = v[8]; sunHeal = v[9]; earthPos = v[10]; earthArmor = v[11];
    qint32 g;
    s >> g;
    gold = g;
    weapon = readItem(s);
    armor = readItem(s);
    qint32 n;
    s >> n;
    bag.clear();
    for (int i = 0; i < n && i < 100; i++)
        bag.append(readItem(s));
    for (int i = 0; i < 12; i++) {
        qint32 a, b;
        s >> a >> b;
        potionImage[i] = a;
        scrollImage[i] = b;
    }
    {
        qint32 r, t, ns, x;
        s >> r >> t >> ns;
        race = r;
        reloadHeroSheet();
        trait = t;
        s >> autoTrain;
        for (int i = 0; i < ns && i < 64; i++) {
            qint32 a, b, c, d;
            s >> a >> b >> c >> d;
            if (i < SK_COUNT) {
                skLvl[i] = qBound(0, (int)a, (int)SK_MAX);
                skXP[i] = qMax(0, (int)b);
                skState[i] = qBound(0, (int)c, 2);
                skUse[i] = qMax(0, (int)d);
            }
        }
        qint32 b1, b2, b3, b4, b5;
        s >> b1 >> b2 >> b3 >> b4 >> b5 >> hungerMul >> expMul >> goldMul >> regenTurns;
        bonusDmg = b1; bonusDR = b2; critChance = b3; stealthBonus = b4; extraItems = b5;
        qint32 cm, no;
        s >> cm >> no;
        choiceMode = cm;
        choiceOpts.clear();
        for (int i = 0; i < no && i < 10; i++) { s >> x; choiceOpts << x; }
    }

    for (int i = 0; i < levels.size(); i++)
        delete levels[i];
    levels.fill(0, 27);
    mobsByDepth.clear();  mobsByDepth.resize(27);
    heapsByDepth.clear(); heapsByDepth.resize(27);
    plantsByDepth.clear(); plantsByDepth.resize(27);

    for (int d = 1; d < 27; d++) {
        bool has;
        s >> has;
        if (!has)
            continue;
        Level* L = new Level();
        levels[d] = L;
        qint32 a[14];
        s >> a[0] >> a[1] >> a[2] >> a[3] >> a[4] >> a[5] >> a[6] >> a[7] >> a[8];
        s >> L->wantShop;
        s >> a[9] >> a[10] >> a[11] >> a[12] >> a[13];
        L->depth = a[0]; L->feeling = a[1]; L->entrance = a[2]; L->exit = a[3];
        L->vault = a[4]; L->vaultLeft = a[5]; L->vaultTop = a[6]; L->vaultRight = a[7]; L->vaultBottom = a[8];
        L->shopKeeper = a[9]; L->shopLeft = a[10]; L->shopTop = a[11]; L->shopRight = a[12]; L->shopBottom = a[13];
        QByteArray m;
        s >> m;
        for (int i = 0; i < Level::LENGTH; i++)
            L->map[i] = i < m.size() ? (unsigned char)m[i] : (int)Terrain::WALL;
        readBools(s, L->visited, Level::LENGTH);
        readBools(s, L->mapped, Level::LENGTH);
        if (version >= 5) {
            qint32 b[11];
            s >> L->bossLayout >> b[0] >> b[1] >> b[2] >> b[3] >> b[4] >> b[5] >> b[6] >> b[7] >> b[8] >> b[9] >> b[10];
            L->bossState = b[0]; L->arenaDoor = b[1]; L->bossL = b[2]; L->bossT = b[3]; L->bossR = b[4];
            L->bossB = b[5]; L->homeL = b[6]; L->homeT = b[7]; L->homeR = b[8]; L->homeB = b[9];
            L->ironKeyCell = b[10];
        }
        if (version >= 9) {
            qint32 al;
            s >> al;
            L->altar = al;
        }
        if (version >= 11) {
            qint32 np, nk;
            s >> np >> nk;
            L->npc = np; L->npcKind = nk;
        }
        L->buildFlagMaps();
        if (L->shopKeeper >= 0)
            L->passable[L->shopKeeper] = false;

        qint32 cnt;
        s >> cnt;
        for (int i = 0; i < cnt && i < 200; i++) {
            Mob o;
            qint32 id, ty, pos, hp, ht, st, tg, pz, te, po, co;
            s >> id >> ty >> pos >> o.flip >> hp >> ht >> st >> tg >> o.time >> o.alerted >> o.enemySeen
              >> pz >> te >> po >> co;
            o.id = id; o.type = ty; o.pos = o.fromPos = pos; o.HP = hp; o.HT = ht;
            o.state = st; o.target = tg; o.paralyzeT = pz; o.terrorT = te; o.poisonT = po; o.confuseT = co;
            if (version >= 4) {
                qint32 bt, bf;
                s >> bt >> bf;
                o.bossT = bt; o.bossF = bf;
            }
            if (version >= 14) {
                qint32 dn; float rv;
                s >> dn >> rv;
                o.down = dn; o.reviveT = gameTime + rv;
                if (dn) { o.alive = false; o.dieT = 1.0f; }
            }
            if (version >= 3) {
                bool hasLoot;
                s >> hasLoot;
                if (hasLoot)
                    o.loot = readItem(s);
            }
            if (o.type < 0 || o.type >= MOB_TYPES)
                o.type = 0;
            o.anim.play(mobInfo(o.type).idle);
            mobsByDepth[d].append(o);
        }
        s >> cnt;
        for (int i = 0; i < cnt && i < 1024; i++) {
            Heap h;
            qint32 pos, price, bo, ni;
            s >> pos >> h.seen >> price >> bo >> ni;
            h.pos = pos;
            h.price = price;
            h.bones = bo;
            for (int k = 0; k < ni && k < 100; k++)
                h.items.append(readItem(s));
            heapsByDepth[d].append(h);
        }
        s >> cnt;
        for (int i = 0; i < cnt && i < 1024; i++) {
            qint32 pos, ty;
            s >> pos >> ty;
            PlantSpot p;
            p.pos = pos;
            p.type = ty;
            plantsByDepth[d].append(p);
        }
    }
    clearBlobs();
    burnT = 0;
    if (version < 8) {                    // old clouds are simply dropped
        qint32 nc;
        s >> nc;
        for (int i = 0; i < nc && i < 100; i++) {
            qint32 ty, tu2, nn, cell;
            s >> ty >> tu2 >> nn;
            for (int k = 0; k < nn && k < Level::LENGTH; k++)
                s >> cell;
        }
    } else {
        for (int b = 0; b < BLOB_COUNT; b++) {
            qint32 n;
            s >> n;
            for (int k = 0; k < n && k < Level::LENGTH; k++) {
                qint32 cell, val;
                s >> cell >> val;
                if (cell >= 0 && cell < Level::LENGTH && val > 0) {
                    blob[b][cell] = val;
                    blobVol[b] += val;
                }
            }
        }
        qint32 bt;
        s >> bt;
        burnT = bt;
    }
    quint32 end;
    s >> end;
    if (s.status() != QDataStream::Ok || end != SAVE_MAGIC || d32 < 1 || d32 > MAX_DEPTH || !levels[d32])
        return false;                     // damaged file: the caller starts a new game

    nextMobId = nm; kills = ki; turns = tu; shopDepth = sd;
    depth = d32;
    level = levels[depth];

    // the screen side of things, as enterLevel does it
    dead = false;
    deathT = 0.0f;
    invOpen = false;
    invSel = -1;
    invMode = 0;
    throwKind = -1;
    pickupCell = -1;
    heroBusyT = 0.0f;
    attackTarget = -1;
    autoFight = false;
    exploring = false;
    targetCell = -1;
    floats.clear();
    leaves.clear();
    for (int i = 0; i < Level::LENGTH; i++)
        exploreSkip[i] = false;
    manualCam = false;
    hero.place(hc);
    hero.flip = hflip;
    heroToIdle();
    rebuildTerrainCache();
    updateFov();
    followHero(0.0f, true);
    transT = 0.5f;
    checkNewEnemies(false);
    loadBones();                          // still waiting on its floor, if not placed yet
    showMessage(QString::fromUtf8("เล่นต่อจากที่บันทึกไว้ · ชั้น %1").arg(depth));
    return true;
}

void GameView::deleteSave()
{
    QFile::remove(savePath());
}
