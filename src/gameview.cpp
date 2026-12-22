// gameview.cpp - M1 game screen (+ auto-explore, travel to stairs, vault message)
#include <QtCore/QFile>
#include "gameview.h"
#include "terrain.h"
#include "fov.h"
#include "pathfinder.h"
#include "rng.h"

#include <QApplication>
#include <QCloseEvent>
#include <QPainter>
#include <QImageReader>
#include <QDir>
#include <QFile>
#include <QMouseEvent>
#include <QTouchEvent>
#include <QtCore/qmath.h>
#include <QKeyEvent>
#include <QtCore/QTimerEvent>

// ---- animations (frame numbers from HeroSprite.java)
static const int HERO_IDLE[] = { 0, 0, 0, 1, 0, 0, 1, 1 };
static const int HERO_RUN[]  = { 2, 3, 4, 5, 6, 7 };
static const Anim heroIdle = { HERO_IDLE, 8, 1.0f, true };
static const Anim heroRun  = { HERO_RUN, 6, 20.0f, true };

static const float STEP_TIME = 0.15f;   // seconds per cell when walking
static const int VIEW_DISTANCE = 8;     // Hero.viewDistance

GameView::GameView(QWidget* parent)
    : QWidget(parent),
      level(0), depth(0), battleMode(false), battleT(0), battleDrop(0), vsPending(0), autoLoot(false), lootTarget(-1),
      assetsOk(false), cacheOk(false),
      targetCell(-1), exploring(false),
      waterT(0.0f), titleOpen(true), hasSave(false), titleT(0), classSel(0), titleBtnN(0), camX(0.0f), camY(0.0f), manualCam(false), mapZoom(1.0f), pinching(false), pinchStartDist(0), pinchStartZoom(1),
      pressed(false), dragging(false),
      transT(0.0f), searchT(0.0f), messageT(0.0f),
      lastMs(0), frames(0), fps(0), fpsMs(0),
      perfMode(0),
      tWater(0), tFloor(0), tFog(0), tHud(0), tLogic(0),
      sWater(0), sFloor(0), sFog(0), sHud(0), sLogic(0),
      stepCount(0), sSteps(0)
{
    // hero/monster numbers are set by newGame() below
    heroHP = heroHT = 20; heroLvl = 1; heroExp = 0; heroAtk = 10; heroDef = 5; heroStr = 11;
    heroBusyT = 0.0f; attackTarget = -1; autoFight = dead = won = godMode = false; keySkel = keyIron = 0; heroClass = 0; wandCharges = 0; wandAcc = 0.0f; god = piety = godT = godBuff = 0; godOffered = false; resetSub(); resetNpc(); trapConfirm = -1; burnT = 0; pendThrow = false; clearBlobs(); altarMode = false; travelDepth = travelTries = 0; deathT = 0.0f;
    killerType = -1; deathDepth = kills = turns = 0;
    gameTime = regenAcc = respawnAcc = 0.0f; nextMobId = 1; fovDirty = false;

    setAttribute(Qt::WA_AcceptTouchEvents, true);
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setFocusPolicy(Qt::StrongFocus);

    Terrain::init();
    gold = 0; invOpen = false; invSel = -1; pickupCell = -1;
    for (int i = 0; i < 12; i++) { potionImage[i] = 56 + i; scrollImage[i] = i < 8 ? 40 + i : 68 + i; }
    invMode = 0; throwKind = -1; throwSlot = -1; pendThrow = false; burnT = 0; clearBlobs(); altarMode = false; travelDepth = travelTries = 0;
    hunger = starveAcc = turnAcc = 0.0f;
    resetPerks();
    bonesDepth = -1; bonesInfo = 0;
    poisonT = rootT = slowT = confuseT = 0;
    sunPos = earthPos = -1; sunHeal = earthArmor = 0;
    shopDepth = 3; vialPlaced = false; keeperT = 0.0f;
    plantsByDepth.resize(27);
    levitateT = mindT = invisT = heroParalyzeT = 0;
    for (int b = 0; b < 3; b++) invBtnAct[b] = 0;
    loadAssets();
    if (!g_audio) {
        g_audio = new Audio;
        g_audio->start();
        QFile vf(savePath() + QString::fromLatin1(".vol"));
        if (vf.open(QIODevice::ReadOnly)) {
            QByteArray b = vf.readAll();
            if (!b.isEmpty() && b[0] >= '0' && b[0] <= '3') g_audio->setLevel(b[0] - '0');
        }
    }
    fogImg = QImage(Level::WIDTH + 2, Level::HEIGHT + 2, QImage::Format_ARGB32);  // 1-cell black border
    fogWinX = fogWinY = fogWinW = fogWinH = 0;
    fogHiDirty = true;
    fogBuilds = 0;
    sFogBuilds = 0;
    warmStep = 0;
    hudView = 0;

    levels.fill(0, MAX_DEPTH + 1);
    saveAcc = 0.0f;
    hasSave = loadGame();
    if (!hasSave)
        newGame();
    titleOpen = true;

    clock.start();
    startTimer(30);
}

GameView::~GameView()
{
    for (int i = 0; i < levels.size(); i++)
        delete levels[i];
}

void GameView::loadAssets()
{
    bool ok = true;
    {   // diagnostics (shown only if something fails to load)
        QImageReader rd(":/assets/tiles0.png");
        QImage probe = rd.read();
        assetDiag = QString("exists=%1 dirCount=%2 readErr=[%3] null=%4 qt=%5 ")
            .arg(QFile::exists(":/assets/tiles0.png") ? 1 : 0)
            .arg(QDir(":/assets").count())
            .arg(rd.errorString())
            .arg(probe.isNull() ? 1 : 0)
            .arg(QString::fromLatin1(qVersion()));
    }
    for (int r = 0; r < REGIONS; r++) {
        if (!tiles[r].load(QString(":/assets/tiles%1.png").arg(r), 16, 16, SCALE)) {
            ok = false; assetError += QString("tiles%1 ").arg(r);
        }
        if (!water[r].load(QString(":/assets/water%1.png").arg(r), 32, 32, SCALE)) {
            ok = false; assetError += QString("water%1 ").arg(r);
        }
    }
    // hero sheet: one row per armour tier, 15 px high. Tier 0 = cloth.
    if (!itemSheet.load(":/assets/items.png", 16, 16, SCALE, QRect(0, 0, 128, 256))) {
        ok = false; assetError += "items.png ";
    }
    if (!plantSheet.load(":/assets/plants.png", 16, 16, SCALE, QRect(0, 0, 128, 16))) {
        ok = false; assetError += "plants.png ";
    }
    if (!npcSheet[1].load(":/assets/ghost.png", 14, 15, SCALE, QRect(0, 0, 28, 15))
        || !npcSheet[2].load(":/assets/wandmaker.png", 12, 14, SCALE, QRect(0, 0, 24, 14))
        || !npcSheet[3].load(":/assets/blacksmith.png", 14, 14, SCALE, QRect(0, 0, 28, 14))) {
        ok = false; assetError += "npc.png ";
    }
    if (!keeperSheet.load(":/assets/shopkeeper.png", 14, 14, SCALE, QRect(0, 0, 28, 14))) {
        ok = false; assetError += "shopkeeper.png ";
    }
    // hero sheet: 21 frames a row, one row per armor tier (0 none .. 5 plate)
    if (!heroSheet.load(":/assets/warrior.png", 12, 15, SCALE, QRect(0, 0, 252, 105))) {
        ok = false; assetError += "warrior ";
    }
    // monsters: first row of each sheet only
    for (int t = 0; t < MOB_TYPES; t++) {
        const MobInfo& mi = mobInfo(t);
        if (!mobSheets[t].load(mi.sheet, mi.fw, mi.fh, SCALE, QRect(0, 0, 256, mi.fh))) {
            ok = false; assetError += QString(mi.sheet) + " ";
        }
    }
    assetsOk = ok;
}

// ------------------------------------------------------------------ floors

void GameView::enterLevel(int newDepth, bool descending)
{
    if (newDepth < 1 || newDepth > MAX_DEPTH)
        return;
    if (battleMode && level && newDepth != depth)
        return;                           // Battle World: one map only
    depth = newDepth;
    if (descending) playSound(SND_DESCEND, 80);
    bool fresh = false;
    if (!levels[depth]) {
        levels[depth] = new Level();
        levels[depth]->wantShop = (depth == shopDepth);
        levels[depth]->create(depth);
        fresh = true;
    }
    level = levels[depth];
    if (fresh) {
        placeAltar();
        placePot();
        placeNpc();
        setupShop();
        if (!level->bossLayout)
            placePrizes();
        spawnMobs();
        if (!level->bossLayout)
            spawnItems();
        placeBones();
    }
    {   // monsters on this floor were frozen while the hero was away
        QVector<Mob>& v = mobs();
        for (int i = 0; i < v.size(); i++) {
            v[i].time = gameTime + Random::Float();
            v[i].seen = false;
            v[i].moveT = 1.0f;
            v[i].fromPos = v[i].pos;
        }
    }
    attackTarget = -1;
    autoFight = false;
    floats.clear();
    leaves.clear();
    clearBlobs();                         // gas does not follow you down
    pendThrow = false;
    flights.clear();
    splashes.clear();
    throwKind = -1;

    hero.place(descending ? level->entrance : level->exit);
    hero.anim.play(&heroIdle);
    targetCell = -1;
    exploring = false;
    for (int i = 0; i < Level::LENGTH; i++)
        exploreSkip[i] = false;
    manualCam = false;

    rebuildTerrainCache();
    updateFov();
    followHero(0.0f, true);
    transT = 0.5f;
    checkNewEnemies(false);
    saveGame();                           // autosave on every floor change

    QString feel;
    switch (level->feeling) {
    case Level::WATER: feel = QString::fromUtf8("ได้ยินเสียงน้ำไหลอยู่รอบตัว"); break;
    case Level::GRASS: feel = QString::fromUtf8("ชั้นนี้มีพืชขึ้นรกไปหมด"); break;
    case Level::CHASM: feel = QString::fromUtf8("พื้นชั้นนี้ดูไม่มั่นคงเลย"); break;
    default:           feel = QString::fromUtf8("ชั้น %1").arg(depth); break;
    }
    if (Level::testVaults) {
        if (level->vault >= 0) {
            // test build: show the vault room on the map and say which one
            for (int y = level->vaultTop; y <= level->vaultBottom; y++)
                for (int x = level->vaultLeft; x <= level->vaultRight; x++)
                    level->mapped[x + y * Level::WIDTH] = true;
            rebuildFog();
            showMessage(QString::fromUtf8("ชั้น %1 · [ทดสอบ] มี%2 · ห้องที่เห็นลาง ๆ สีน้ำตาลในหมอก")
                        .arg(depth).arg(Level::vaultName(level->vault)));
        } else {
            showMessage(QString::fromUtf8("ชั้น %1 · [ทดสอบ] ห้องเล็กเกินไป ชั้นนี้ไม่มีห้องพิเศษ").arg(depth));
        }
    } else if (level->vault >= 0 && level->feeling == Level::NONE) {
        showMessage(QString::fromUtf8("ชั้น %1 · รู้สึกว่ามีห้องพิเศษซ่อนอยู่").arg(depth));
    } else {
        showMessage(feel);
    }
}

void GameView::showMessage(const QString& s)
{
    message = s;
    messageT = 3.0f;
}

void GameView::setCell(int cell, int terrain)
{
    level->set(cell, terrain);
    redrawCacheCell(cell);
}

// HighGrass.trample: walking through tall grass flattens it (it stops
// blocking the view) and a few leaves fly up and fall down
void GameView::trample(int cell)
{
    setCell(cell, Terrain::GRASS);
    grassDrop(cell);
    static const QRgb C1[5] = { 0x48763c, 0x6a723d, 0x534f3e, 0x4b6636, 0x801500 };
    static const QRgb C2[5] = { 0x59994a, 0x88924c, 0xb9d661, 0xf2f2f2, 0xa68521 };
    int r = level->region() < 5 ? level->region() : 4;
    QColor c1(C1[r]), c2(C2[r]);
    for (int k = 0; k < 4; k++) {
        Leaf l;
        l.x = ((cell % Level::WIDTH) + Random::Float(0.1f, 0.9f)) * TILE;
        l.y = ((cell / Level::WIDTH) + Random::Float(0.3f, 0.9f)) * TILE;
        l.vx = Random::Float(-8.0f, 8.0f) * SCALE;
        l.vy = -20.0f * SCALE;
        l.size = Random::Float(2.0f, 3.0f) * SCALE;
        l.life = l.t = 1.2f;
        float m = Random::Float();
        l.c = QColor(c1.red() + (int)((c2.red() - c1.red()) * m),
                     c1.green() + (int)((c2.green() - c1.green()) * m),
                     c1.blue() + (int)((c2.blue() - c1.blue()) * m));
        leaves.append(l);
    }
}

void GameView::updateFov()
{
    if (subClass == 8) {                  // the Warden sees through tall grass
        static bool los[Level::LENGTH];
        for (int i = 0; i < Level::LENGTH; i++)
            los[i] = level->losBlocking[i] && level->map[i] != Terrain::HIGH_GRASS;
        Fov::castShadow(hero.x, hero.y, los, fov, VIEW_DISTANCE);
    } else {
        Fov::castShadow(hero.x, hero.y, level->losBlocking, fov, VIEW_DISTANCE);
    }
    for (int i = 0; i < Level::LENGTH; i++)
        if (fov[i])
            level->visited[i] = true;
    QList<Heap>& hs = heaps();
    for (int i = 0; i < hs.size(); i++)
        if (fov[hs[i].pos])
            hs[i].seen = true;
    rebuildFog();
}

// FogOfWar.java colours
void GameView::rebuildFog()
{
    fogImg.fill(qRgba(0, 0, 0, 0xff));
    for (int y = 0; y < Level::HEIGHT; y++) {
        QRgb* line = (QRgb*)fogImg.scanLine(y + 1) + 1;
        for (int x = 0; x < Level::WIDTH; x++) {
            int c = x + y * Level::WIDTH;
            QRgb v;
            if (fov[c])
                v = qRgba(0, 0, 0, 0);
            else if (level->visited[c])
                v = qRgba(0x11, 0x11, 0x11, 0xcc);
            else if (level->mapped[c])
                v = qRgba(0x44, 0x22, 0x11, 0xcc);
            else
                v = qRgba(0, 0, 0, 0xff);
            line[x] = v;
        }
    }
    fogPix = QPixmap::fromImage(fogImg);
    fogHiDirty = true;
}

// Smooth fog for the window of cells wx..wx+ww-1, wy..wy+wh-1.
// Each cell colour sits at the cell centre and is blended (bilinear) towards
// its neighbours, like the GPU texture filtering in the original game.
// Done once per change, in integer maths, into a premultiplied image that is
// then drawn 2x without smoothing every frame (cheap).
void GameView::rebuildFogHi(int wx, int wy, int ww, int wh)
{
    const int R = FOG_RES;
    const int W = ww * R, H = wh * R;
    if (fogHi.width() != W || fogHi.height() != H)
        fogHi = QImage(W, H, QImage::Format_ARGB32_Premultiplied);
    fogWinX = wx; fogWinY = wy; fogWinW = ww; fogWinH = wh;

    // premultiplied cell values for cells wx-1 .. wx+ww (one extra each side)
    const int CW = ww + 2, CH = wh + 2;
    static int cell[64 * 64][4];
    for (int j = 0; j < CH; j++) {
        for (int i = 0; i < CW; i++) {
            int x = wx - 1 + i, y = wy - 1 + j;
            QRgb c = qRgba(0, 0, 0, 255);
            if (x >= -1 && y >= -1 && x <= Level::WIDTH && y <= Level::HEIGHT)
                c = fogImg.pixel(x + 1, y + 1);
            int a = qAlpha(c);
            int* v = cell[i + j * CW];
            v[0] = qRed(c) * a / 255; v[1] = qGreen(c) * a / 255; v[2] = qBlue(c) * a / 255; v[3] = a;
        }
    }
    // horizontal position table: for pixel x, left cell index and weight 0..256
    static int colI[64 * 16], colW[64 * 16];
    for (int x = 0; x < W; x++) {
        int u = (x * 2 + 1) * 128 / R - 128 + 256;   // position * 256, from left extra cell centre
        colI[x] = u >> 8;
        colW[x] = u & 255;
    }
    static int line[66][4];
    for (int y = 0; y < H; y++) {
        int v = (y * 2 + 1) * 128 / R - 128 + 256;
        int j = v >> 8, fy = v & 255;
        const int* top = cell[j * CW];
        const int* bot = cell[(j + 1) * CW];
        for (int i = 0; i < CW; i++)
            for (int k = 0; k < 4; k++)
                line[i][k] = top[i * 4 + k] + (((bot[i * 4 + k] - top[i * 4 + k]) * fy) >> 8);
        QRgb* out = (QRgb*)fogHi.scanLine(y);
        for (int x = 0; x < W; x++) {
            const int* a = line[colI[x]];
            const int* b = line[colI[x] + 1];
            int fx = colW[x];
            int r = a[0] + (((b[0] - a[0]) * fx) >> 8);
            int g = a[1] + (((b[1] - a[1]) * fx) >> 8);
            int bl = a[2] + (((b[2] - a[2]) * fx) >> 8);
            int al = a[3] + (((b[3] - a[3]) * fx) >> 8);
            out[x] = ((unsigned)al << 24) | (r << 16) | (g << 8) | bl;
        }
    }
    fogHiPix = QPixmap::fromImage(fogHi);
    fogHiDirty = false;
    fogBuilds++;
}

// Fog is drawn with whole source pixels and the leftover camera offset moved
// to the screen position, so it scrolls exactly with the floor.
void GameView::drawFog(QPainter& p)
{
    const int cx0 = (int)camX, cy0 = (int)camY;
    if (perfMode == 0) {
        // window: cells on screen + 2 spare on each side
        int firstX = (cx0 >= 0 ? cx0 / TILE : -1 - (-cx0 - 1) / TILE);
        int firstY = (cy0 >= 0 ? cy0 / TILE : -1 - (-cy0 - 1) / TILE);
        int lastX = (cx0 + wvw() - 1) / TILE, lastY = (cy0 + wvh() - 1) / TILE;
        if (fogHiDirty || firstX < fogWinX || firstY < fogWinY
            || lastX >= fogWinX + fogWinW || lastY >= fogWinY + fogWinH) {
            int ww = wvw() / TILE + 5, wh = wvh() / TILE + 5;
            if (ww > 60) ww = 60;
            if (wh > 60) wh = 60;
            rebuildFogHi(firstX - 2, firstY - 2, ww, wh);
        }
        const int scale = TILE / FOG_RES;                 // 2
        int ox = cx0 - fogWinX * TILE, oy = cy0 - fogWinY * TILE;   // >= 0
        int sx = ox / scale, sy = oy / scale;
        int rx = ox - sx * scale, ry = oy - sy * scale;
        int sw = (wvw() + rx) / scale + 1, sh = (wvh() + ry) / scale + 1;
        p.drawPixmap(QRect(-rx, -ry, sw * scale, sh * scale), fogHiPix, QRect(sx, sy, sw, sh));
    } else {
        // hard-edged: one pixel per cell, whole cells only
        int ox = cx0 + TILE, oy = cy0 + TILE;             // fog image starts at cell -1
        int sx = ox >= 0 ? ox / TILE : 0, sy = oy >= 0 ? oy / TILE : 0;
        int rx = ox - sx * TILE, ry = oy - sy * TILE;
        int sw = (wvw() + rx) / TILE + 1, sh = (wvh() + ry) / TILE + 1;
        p.drawPixmap(QRect(-rx, -ry, sw * TILE, sh * TILE), fogPix, QRect(sx, sy, sw, sh));
    }
}

void GameView::rebuildTerrainCache()
{
    if (!assetsOk)
        return;
    const Sheet& t = tiles[level->region() < REGIONS ? level->region() : REGIONS - 1];
    if (terrainCache.isNull()) {
        terrainCache = QPixmap(Level::WIDTH * TILE, Level::HEIGHT * TILE);
        cacheOk = !terrainCache.isNull();
    }
    if (!cacheOk)
        return;
    terrainCache.fill(Qt::transparent);
    QPainter p(&terrainCache);
    if (perfMode == 2) {
        const QPixmap& wp = water[level->region() < REGIONS ? level->region() : REGIONS - 1].pix;
        for (int c = 0; c < Level::LENGTH; c++)
            if (level->water[c])
                p.drawTiledPixmap(QRect((c % Level::WIDTH) * TILE, (c / Level::WIDTH) * TILE, TILE, TILE), wp,
                                  QPoint(((c % Level::WIDTH) * TILE) % wp.width(), ((c / Level::WIDTH) * TILE) % wp.height()));
    }
    for (int y = 0; y < Level::HEIGHT; y++)
        for (int x = 0; x < Level::WIDTH; x++)
            t.draw(p, x * TILE, y * TILE, level->map[x + y * Level::WIDTH]);
}

void GameView::redrawCacheCell(int cell)
{
    if (!cacheOk || !assetsOk)
        return;
    const Sheet& t = tiles[level->region() < REGIONS ? level->region() : REGIONS - 1];
    int x = (cell % Level::WIDTH) * TILE, y = (cell / Level::WIDTH) * TILE;
    QPainter p(&terrainCache);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(x, y, TILE, TILE, Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    if (perfMode == 2 && level->water[cell]) {
        const QPixmap& wp = water[level->region() < REGIONS ? level->region() : REGIONS - 1].pix;
        p.drawTiledPixmap(QRect(x, y, TILE, TILE), wp, QPoint(x % wp.width(), y % wp.height()));
    }
    t.draw(p, x, y, level->map[cell]);
}

// ------------------------------------------------------------------ logic

void GameView::timerEvent(QTimerEvent*)
{
    int now = clock.elapsed();
    float dt = (now - lastMs) / 1000.0f;
    lastMs = now;
    if (dt > 0.1f) dt = 0.1f;     // after a pause (call, menu) do not jump
    if (dt < 0.0f) dt = 0.0f;
    int t0 = clock.elapsed();
    tick(dt);
    tLogic += clock.elapsed() - t0;
    QWidget::update();
}

static int cheb8_(int a, int b)
{
    return qMax(qAbs(a % Level::WIDTH - b % Level::WIDTH), qAbs(a / Level::WIDTH - b / Level::WIDTH));
}

void GameView::tapCell(int cell)
{
    if (cell < 0 || cell >= Level::LENGTH)
        return;

    if (travelDepth > 0)
        stopTravel(QString::fromUtf8("หยุดเดินทาง"));
    autoLoot = false;

    // an NPC: talk to it standing next to it
    if (level->npc >= 0 && cell == level->npc) {
        if (cheb8_(cell, hero.cell()) <= 1 && !hero.moving())
            openNpc();
        else
            showMessage(QString::fromUtf8("เดินไปยืนข้างๆ แล้วแตะอีกครั้งเพื่อคุย"));
        return;
    }

    // the alchemy pot: use it standing next to (or on) it
    if (level->map[cell] == Terrain::ALCHEMY && fov[cell]) {
        if (qMax(qAbs(cell % Level::WIDTH - hero.x), qAbs(cell / Level::WIDTH - hero.y)) <= 1 && !hero.moving()) {
            alchSel[0] = alchSel[1] = alchSel[2] = -1;
            openChoice(CHOOSE_ALCHEMY);
            return;
        }
    }

    // the god altar: pray when standing next to it
    if (level->altar >= 0 && cell == level->altar) {
        if (qMax(qAbs(cell % Level::WIDTH - hero.x), qAbs(cell / Level::WIDTH - hero.y)) <= 1 && !hero.moving()) {
            useAltar();
        } else {
            showMessage(QString::fromUtf8("แท่นบูชา · เดินไปยืนข้างๆ แล้วแตะอีกครั้ง"));
        }
        return;
    }

    // any tap on the map takes control back from auto-explore
    if (exploring) {
        stopExplore(QString::fromUtf8("หยุดสำรวจ"));
        targetCell = -1;
        if (cell == hero.cell())
            return;
    }

    autoFight = false;

    // aiming a potion: this tap is the target
    if (throwKind >= 0) {
        int kind = throwKind;
        throwKind = -1;
        if (cell == hero.cell() || hero.moving() || heroBusyT > 0.0f) {
            showMessage(QString::fromUtf8("ยกเลิกการปา"));
            return;
        }
        throwAt(cell, kind);
        return;
    }

    if (cell == level->shopKeeper && fov[cell]) {
        showMessage(QString::fromUtf8("พ่อค้า: ยินดีต้อนรับ! แตะของเพื่อดูราคา · ขายของได้ในกระเป๋า"));
        return;
    }

    // tap on a monster you can see: go and hit it
    Mob* m = mobAt(cell);
    if (m && fov[cell]) {
        attackTarget = m->id;
        targetCell = -1;
        manualCam = false;
        return;
    }
    attackTarget = -1;

    // tap on the hero: pick up, use the stairs he stands on, or search
    if (cell == hero.cell() && !hero.moving()) {
        if (heroBusyT > 0.0f)
            return;
        if (heapAt(cell)) {
            if (heapAt(cell)->price > 0) buyHere();
            else pickUp();
            return;
        }
        targetCell = cell;
        arrived(true);
        return;
    }
    // a known trap: walk onto it only on purpose (tap twice)
    if (!level->passable[cell] && isTrapTile(level->map[cell]) && (level->visited[cell] || level->mapped[cell])) {
        if (trapConfirm != cell) {
            trapConfirm = cell;
            showMessage(QString::fromUtf8("นี่คือกับดัก! แตะอีกครั้งถ้าจะเหยียบ"));
            return;
        }
        trapConfirm = -1;
        targetCell = cell;
        manualCam = false;
        return;
    }
    // only walk to cells you know and can stand on (like the original)
    if (!level->passable[cell] || !(level->visited[cell] || level->mapped[cell]))
        return;
    targetCell = cell;
    Heap* h = heapAt(cell);
    pickupCell = (h && h->seen) ? cell : -1;
    manualCam = false;
}

void GameView::debugTapCell(int cell)
{
    tapCell(cell);
}

void GameView::stepHero()
{
    if (exploring) {
        // standing on items: pick them up first (if they do not fit, leave them)
        if (heapAt(hero.cell()) && heapAt(hero.cell())->price == 0 && !exploreSkip[hero.cell()]) {
            exploreSkip[hero.cell()] = true;
            if (pickUp())
                return;
        }
        // pick the nearest unexplored edge again on every step, so the hero
        // never walks to a place that was already seen on the way
        int c = findFrontier();
        if (c == hero.cell()) {
            exploreSkip[c] = true;      // standing here did not uncover more
            c = findFrontier();
        }
        if (c < 0) {
            stopExplore(level->visited[level->exit] || level->mapped[level->exit]
                        ? QString::fromUtf8("สำรวจชั้นนี้ครบแล้ว · กดปุ่ม \"บันได\" เพื่อลงชั้นถัดไป")
                        : QString::fromUtf8("สำรวจครบเท่าที่ไปได้ · ลองแตะตัวละครเพื่อค้นหาประตูลับ"));
            return;
        }
        targetCell = c;
    }

    // going to hit a monster: hit it when next to it, else walk to it
    if (attackTarget >= 0) {
        Mob* m = mobById(attackTarget);
        if (!m || !m->alive || !fov[m->pos]) {
            attackTarget = -1;
            targetCell = -1;
            hero.anim.play(&heroIdle);
            return;
        }
        int dx = m->pos % Level::WIDTH - hero.x, dy = m->pos / Level::WIDTH - hero.y;
        if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1) {
            if (!autoFight)
                attackTarget = -1;        // one tap = one hit
            targetCell = -1;
            heroAttack(*m);
            return;
        }
        targetCell = m->pos;
    }

    if (targetCell < 0)
        return;
    if (hero.cell() == targetCell) {
        arrived(false);
        return;
    }
    if (rootT > 0) {                      // mystery meat: legs gone numb
        targetCell = -1;
        exploring = false;
        hero.anim.play(&heroIdle);
        showMessage(QString::fromUtf8("ขาชา ขยับไม่ได้ (อีก %1 เทิร์น) · แตะตัวเองเพื่อรอ").arg(rootT));
        return;
    }
    for (int i = 0; i < Level::LENGTH; i++)
        allowed[i] = (level->passable[i] || (levitateT > 1 && level->pit[i]))
                     && (level->visited[i] || level->mapped[i] || attackTarget >= 0);
    if (keyIron > 0 || keySkel > 0)       // a key opens its locked door on the way
        for (int i = 0; i < Level::LENGTH; i++) {
            if (keyIron > 0 && level->map[i] == Terrain::LOCKED_DOOR && (level->visited[i] || level->mapped[i]))
                allowed[i] = true;
            if (keySkel > 0 && level->map[i] == Terrain::LOCKED_EXIT && (level->visited[i] || level->mapped[i]))
                allowed[i] = true;
        }
    if (targetCell >= 0 && isTrapTile(level->map[targetCell]))     // a trap chosen on purpose
        allowed[targetCell] = true;
    int next;
    {   // walk around the monsters you can see; if that is impossible, take
        // the plain path (a monster may be standing in the only corridor)
        QVector<Mob>& v = mobs();
        static bool plain[Level::LENGTH];
        for (int i = 0; i < Level::LENGTH; i++)
            plain[i] = allowed[i];
        for (int i = 0; i < v.size(); i++)
            if (v[i].alive && v[i].pos != targetCell && fov[v[i].pos])
                allowed[v[i].pos] = false;
        // known plants are walked around unless you tap one on purpose
        const QList<PlantSpot>& ps = plants();
        for (int i = 0; i < ps.size(); i++)
            if (ps[i].pos != targetCell && knownCell(ps[i].pos))
                allowed[ps[i].pos] = false;
        next = PathFinder::getStep(hero.cell(), targetCell, allowed);
        if (next < 0)
            next = PathFinder::getStep(hero.cell(), targetCell, plain);
    }
    if (next >= 0 && confuseT > 0 && Random::Int(2) == 0) {   // confused: stumble
        int dx = Random::Int(3) - 1, dy = Random::Int(3) - 1;
        int n = hero.cell() + dx + dy * Level::WIDTH;
        if ((dx || dy) && hero.x + dx >= 0 && hero.x + dx < Level::WIDTH && n >= 0 && n < Level::LENGTH
            && level->passable[n])
            next = n;
    }
    if (next >= 0 && mobAt(next)) {
        Mob* m = mobAt(next);
        targetCell = -1;
        exploring = false;
        if (fov[next] && m->id != attackTarget) {   // a known monster is in the way
            hero.anim.play(&heroIdle);
            showMessage(QString::fromUtf8("%1 ขวางทางอยู่").arg(QString::fromUtf8(mobInfo(m->type).name)));
            return;
        }
        heroAttack(*m);                   // bumped into one you could not see
        return;
    }
    if (next < 0) {
        if (exploring) {                 // cannot get there: try another spot
            exploreSkip[targetCell] = true;
            targetCell = -1;
            return;
        }
        targetCell = -1;
        hero.anim.play(&heroIdle);
        return;
    }

    // a locked door or exit: the key turns and is used up (Hero.actUnlock)
    if ((level->map[next] == Terrain::LOCKED_DOOR && keyIron > 0) || (level->map[next] == Terrain::LOCKED_EXIT && keySkel > 0))
        playSound(SND_UNLOCK);
    if (level->map[next] == Terrain::LOCKED_DOOR && keyIron > 0) {
        keyIron--;
        setCell(next, Terrain::DOOR);
        showMessage(QString::fromUtf8("ไขประตูด้วยกุญแจเหล็ก"));
        updateFov();
        heroSpend(1.0f);
        return;
    }
    if (level->map[next] == Terrain::LOCKED_EXIT && keySkel > 0) {
        keySkel--;
        setCell(next, Terrain::UNLOCKED_EXIT);
        showMessage(QString::fromUtf8("ไขทางออกด้วยกุญแจโครงกระดูก"));
        updateFov();
        heroSpend(1.0f);
        return;
    }

    // leaving an open door: it closes behind you (Door.leave)
    int old = hero.cell();
    if (level->map[old] == Terrain::OPEN_DOOR)
        setCell(old, Terrain::DOOR);

    int nx = next % Level::WIDTH;
    hero.fromX = hero.x; hero.fromY = hero.y;
    if (nx != hero.x)
        hero.flip = nx < hero.x;
    hero.x = nx;
    hero.y = next / Level::WIDTH;
    hero.moveT = 0.0f;
    hero.anim.play(&heroRun);
    stepCount++;
    subStep(next);

    // stepping into a door opens it (Door.enter)
    if (level->map[next] == Terrain::DOOR) {
        setCell(next, Terrain::OPEN_DOOR);
        playSound(SND_DOOR, 70);
        makeNoise(next, 2);               // doors creak
    }
    if (level->water[next] && levitateT <= 0)
        makeNoise(next, 2);               // splashing through water
    if (level->map[next] == Terrain::HIGH_GRASS && levitateT <= 0)
        trample(next);

    pressPlant(next, 0);
    if (dead)
        return;
    if (isTrapTile(level->map[next]))
        trapPress(next);
    if (dead)
        return;
    bool exitKnown = knownCell(level->exit);
    updateFov();
    if (exploring && !exitKnown && knownCell(level->exit))
        showMessage(QString::fromUtf8("เจอบันไดลงแล้ว"));
    // the world takes its turn; a monster coming into view stops explore/travel
    heroSpend(subStepTime());
    if (!dead) {
        autoPickKeys(next);
        bossStep(next);
    }
}

// ------------------------------------------------------------------ auto-explore

void GameView::startExplore()
{
    if (hero.moving() && exploring)
        return;
    if (dead)
        return;
    if (visibleEnemies() > 0) {
        showMessage(QString::fromUtf8("มีศัตรูอยู่ในสายตา · สำรวจไม่ได้ (กด \"สู้\")"));
        return;
    }
    autoFight = false;
    attackTarget = -1;
    exploring = true;
    manualCam = false;
    targetCell = -1;
    showMessage(QString::fromUtf8("กำลังสำรวจ... แตะที่ไหนก็ได้เพื่อหยุด"));
    if (!hero.moving())
        stepHero();
}

void GameView::stopExplore(const QString& why)
{
    exploring = false;
    targetCell = -1;
    if (!hero.moving())
        hero.anim.play(&heroIdle);
    showMessage(why);
}

// Nearest known floor cell (walking distance) that touches a cell the hero
// has never seen. Visible traps are walked around. -1 = nothing left.
int GameView::findFrontier()
{
    static const int DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
    static const int DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
    static int queue[Level::LENGTH];
    static bool seen[Level::LENGTH];
    for (int i = 0; i < Level::LENGTH; i++)
        seen[i] = false;

    int head = 0, tail = 0;
    int start = hero.cell();
    queue[tail++] = start;
    seen[start] = true;
    while (head < tail) {
        int c = queue[head++];
        int cx = c % Level::WIDTH, cy = c / Level::WIDTH;
        if (c != start) {
            Heap* h = heapAt(c);
            if (h && h->seen && h->price == 0 && !exploreSkip[c])
                return c;                   // go and pick up items you can see
        }
        if (!exploreSkip[c] && !heapAt(c)) {
            for (int k = 0; k < 8; k++) {
                int nx = cx + DX[k], ny = cy + DY[k];
                if (Level::inside(nx, ny) && !knownCell(nx + ny * Level::WIDTH))
                    return c;
            }
        }
        for (int k = 0; k < 8; k++) {
            int nx = cx + DX[k], ny = cy + DY[k];
            if (!Level::inside(nx, ny))
                continue;
            int n = nx + ny * Level::WIDTH;
            if (seen[n] || !level->passable[n] || level->avoid[n] || !knownCell(n))
                continue;
            seen[n] = true;
            queue[tail++] = n;
        }
    }
    return -1;
}

void GameView::travelToStairs()
{
    if (exploring)
        stopExplore(QString());
    if (!knownCell(level->exit)) {
        showMessage(QString::fromUtf8("ยังไม่เจอบันไดลง · กด \"สำรวจ\" ก่อน"));
        return;
    }
    if (visibleEnemies() > 0) {
        showMessage(QString::fromUtf8("มีศัตรูอยู่ในสายตา · เดินไปบันไดเองทีละช่อง"));
        return;
    }
    if (level->map[level->exit] == Terrain::LOCKED_EXIT && keySkel <= 0) {
        showMessage(QString::fromUtf8("ทางออกถูกล็อก · ต้องปราบเจ้าของชั้นนี้เพื่อเอากุญแจโครงกระดูก"));
        return;
    }
    autoFight = false;
    attackTarget = -1;
    targetCell = level->exit;
    manualCam = false;
    showMessage(QString::fromUtf8("เดินไปบันไดลง..."));
}

void GameView::arrived(bool fromTap)
{
    int c = hero.cell();
    targetCell = -1;
    hero.anim.play(&heroIdle);
    if (c == pickupCell && heapAt(c)) {
        pickupCell = -1;
        Heap* h = heapAt(c);
        if (h->price > 0)
            showMessage(QString::fromUtf8("%1 ราคา %2 ทอง · แตะตัวละครเพื่อซื้อ")
                        .arg(itemName(h->items[0])).arg(h->price));
        else
            pickUp();
        return;
    }
    pickupCell = -1;
    if (c == level->exit) {
        if (bossAlive() && !level->bossLayout) {   // old saves: the stairs are sealed
            showMessage(QString::fromUtf8("บันไดถูกผนึกไว้! ต้องปราบเจ้าของชั้นนี้ก่อน"));
            return;
        }
        if (depth >= MAX_DEPTH)
            winGame();
        else
            enterLevel(depth + 1, true);
    } else if (c == level->entrance && depth > 1 && !(level->bossState & Level::ST_SEALED)) {
        enterLevel(depth - 1, false);
    } else if (fromTap) {
        search();                         // tapping yourself = search / wait
    }
}

// Hero.search( true ): look carefully at the 8 cells around the hero
void GameView::search()
{
    static const int D[24][2] = { {1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1},
        {2,0},{-2,0},{0,2},{0,-2},{2,1},{2,-1},{-2,1},{-2,-1},{1,2},{-1,2},{1,-2},{-1,-2},{2,2},{2,-2},{-2,2},{-2,-2} };
    int found = 0;
    for (int k = 0; k < (heroClass == 2 ? 24 : 8); k++) {      // rogues search two cells out
        int x = hero.x + D[k][0], y = hero.y + D[k][1];
        if (!Level::inside(x, y))
            continue;
        int c = x + y * Level::WIDTH;
        if (level->secret[c]) {
            setCell(c, Terrain::discover(level->map[c]));
            level->visited[c] = true;
            found++;
        }
    }
    searchT = 0.6f;
    if (found > 0) {
        level->buildFlagMaps();          // keep water/chasm tiles right
        rebuildTerrainCache();
        updateFov();
        playSound(SND_SECRET);
        showMessage(QString::fromUtf8("เจอของซ่อนอยู่!"));
    } else {
        showMessage(QString::fromUtf8("ค้นหารอบตัว... ไม่เจออะไร"));
    }
    heroSpend(2.0f);                      // Hero.TIME_TO_SEARCH
}

void GameView::tick(float dt)
{
    titleT += dt;
    if (titleOpen)
        return;
    waterT += dt;
    keeperT += dt;
    if (transT > 0.0f) transT -= dt;
    if (searchT > 0.0f) searchT -= dt;
    if (messageT > 0.0f) messageT -= dt;

    if (heroBusyT > 0.0f) heroBusyT -= dt;
    if (allyMoveT < 1.0f) allyMoveT += dt / STEP_TIME;
    travelStep();

    // monsters: slide, animate, fade out when dead
    {
        QVector<Mob>& v = mobs();
        for (int i = v.size() - 1; i >= 0; i--) {
            Mob& m = v[i];
            const MobInfo& mi = mobInfo(m.type);
            if (m.moveT < 1.0f) {
                m.moveT += dt / STEP_TIME;
                if (m.moveT >= 1.0f) {
                    m.moveT = 1.0f;
                    m.fromPos = m.pos;
                    if (m.alive && m.anim.current() == mi.run)
                        m.anim.play(mi.idle);
                }
            }
            if (m.alive && m.anim.current() == mi.attackAnim && m.anim.finished())
                m.anim.play(mi.idle);
            m.anim.update(dt);
            if (m.alertT > 0.0f) m.alertT -= dt;
            if (!m.alive && !m.down) {
                m.dieT -= dt;
                if (m.dieT <= 0.0f)
                    v.remove(i);
            }
        }
        for (int i = leaves.size() - 1; i >= 0; i--) {
            Leaf& l = leaves[i];
            l.vy += 25.0f * SCALE * dt;      // gravity (acc 0,25)
            l.x += l.vx * dt;
            l.y += l.vy * dt;
            l.t -= dt;
            if (l.t <= 0.0f)
                leaves.removeAt(i);
        }
        if (pendThrow) {                  // the flask lands: now it breaks
            pendT -= dt;
            if (pendT <= 0.0f) {
                pendThrow = false;
                if (isSeed(pendKind)) plantSeed(pendLand, pendKind);
                else if (isMissile(pendKind)) missileLand(pendLand, pendKind);
                else shatter(pendLand, pendKind);
                heroSpend(isMissile(pendKind) ? missileInfo(pendKind).delay : 1.0f);   // Item.TIME_TO_THROW
            }
        }
        for (int i = zaps.size() - 1; i >= 0; i--) {
            zaps[i].t -= dt;
            if (zaps[i].t <= 0.0f)
                zaps.removeAt(i);
        }
        for (int i = floats.size() - 1; i >= 0; i--) {
            floats[i].t -= dt;
            if (floats[i].t <= 0.0f)
                floats.removeAt(i);
        }
    }

    if (dead) {
        deathT += dt;
        hero.anim.update(dt);
        return;
    }

    if (autoLoot && !choiceMode && !hero.moving() && !dead)
        lootStep();
    if (battleMode && vsPending > 0 && !choiceMode && !hero.moving() && !pendThrow && !dead)
        vsOffer();
    if (subOffer && !choiceMode && !hero.moving() && !pendThrow && !dead) {
        subOffer = false;
        openChoice(CHOOSE_SUBCLASS);
    }

    if (hero.moving()) {
        hero.moveT += dt / (STEP_TIME * subStepTime());
        if (hero.moveT >= 1.0f) {
            hero.moveT = 1.0f;
            heroNextAction();         // next step, or arrive
        }
    } else {
        heroNextAction();
    }
    // nothing more to do: stand still
    if (!dead && !hero.moving() && heroBusyT <= 0.0f && targetCell < 0 && attackTarget < 0
        && !exploring && !autoFight && hero.anim.current() != &heroIdle)
        hero.anim.play(&heroIdle);
    hero.anim.update(dt);

    followHero(dt, false);
}

// sprite top-left in world pixels: centred on the cell, feet on its bottom
// (same as CharSprite.worldToCamera in the original)
void GameView::heroPixel(int& px, int& py) const
{
    float t = hero.moveT;
    float cx = hero.fromX + (hero.x - hero.fromX) * t;
    float cy = hero.fromY + (hero.y - hero.fromY) * t;
    px = (int)((cx + 0.5f) * TILE - heroSheet.frameW() * 0.5f);
    py = (int)((cy + 1.0f) * TILE - heroSheet.frameH());
}

void GameView::followHero(float dt, bool snap)
{
    if (manualCam && !snap)
        return;
    int px, py;
    heroPixel(px, py);
    float wantX = px + heroSheet.frameW() / 2 - wvw() / 2;
    float wantY = py + heroSheet.frameH() / 2 - wvh() / 2;
    float k = snap ? 1.0f : dt * 6.0f;
    if (k > 1.0f) k = 1.0f;
    camX += (wantX - camX) * k;
    camY += (wantY - camY) * k;
    clampCamera();
}

void GameView::setMapZoom(float z)
{
    if (z < 0.5f) z = 0.5f;
    if (z > 3.0f) z = 3.0f;
    float cxm = camX + wvw() / 2.0f, cym = camY + wvh() / 2.0f;
    mapZoom = z;
    camX = cxm - wvw() / 2.0f;
    camY = cym - wvh() / 2.0f;
    clampCamera();
    fogHiDirty = true;
    update();
}

bool GameView::event(QEvent* ev)
{
#if QT_VERSION >= 0x050000
    if (ev->type() == QEvent::TouchBegin || ev->type() == QEvent::TouchUpdate
        || ev->type() == QEvent::TouchEnd || ev->type() == QEvent::TouchCancel) {
        QTouchEvent* te = static_cast<QTouchEvent*>(ev);
        const QList<QTouchEvent::TouchPoint>& pts = te->touchPoints();
        if (pts.size() >= 2 && !invOpen && !choiceMode) {
            QPointF d = pts[0].pos() - pts[1].pos();
            float dist = (float)qSqrt(d.x() * d.x() + d.y() * d.y());
            if (!pinching) {
                pinching = true;
                pinchStartDist = dist > 1 ? dist : 1;
                pinchStartZoom = mapZoom;
                pressed = false;
                dragging = false;
            } else {
                setMapZoom(pinchStartZoom * dist / pinchStartDist);
            }
            ev->accept();
            return true;
        }
        if (pts.size() < 2 && pinching) {
            if (ev->type() == QEvent::TouchEnd || ev->type() == QEvent::TouchCancel)
                pinching = false;
            pressed = false;
            dragging = false;
            ev->accept();
            return true;
        }
        if (ev->type() == QEvent::TouchEnd || ev->type() == QEvent::TouchCancel)
            pinching = false;
    }
#endif
    return QWidget::event(ev);
}

void GameView::clampCamera()
{
    const int worldW = Level::WIDTH * TILE;
    const int worldH = Level::HEIGHT * TILE;
    const int margin = TILE * 2;
    float maxX = worldW - wvw() + margin;
    float maxY = worldH - wvh() + margin;
    if (camX < -margin) camX = -margin;
    if (camY < -margin) camY = -margin;
    if (camX > maxX) camX = maxX;
    if (camY > maxY) camY = maxY;
}

// ------------------------------------------------------------------ input

QPoint GameView::mp(QMouseEvent* e) const
{
    return QPoint((int)(e->pos().x() / zoom()), (int)(e->pos().y() / zoom()));
}

void GameView::mousePressEvent(QMouseEvent* e)
{
    pressed = true;
    dragging = false;
    pressPos = lastPos = mp(e);
}

void GameView::mouseMoveEvent(QMouseEvent* e)
{
    if (!pressed || invOpen)
        return;
    QPoint d = mp(e) - pressPos;
    if (!dragging && (d.x() * d.x() + d.y() * d.y()) > 14 * 14)
        dragging = true;
    if (dragging) {
        QPoint step = mp(e) - lastPos;
        camX -= step.x() / mapZoom;
        camY -= step.y() / mapZoom;
        manualCam = true;
        clampCamera();
    }
    lastPos = mp(e);
}

void GameView::mouseReleaseEvent(QMouseEvent* e)
{
    if (!pressed)
        return;
    pressed = false;
    if (dragging)
        return;
    if (titleOpen) {
        titleTap(mp(e));
        return;
    }
    // full-screen panels sit on top of the top bar: their own buttons (e.g. "close") come first
    if (choiceMode == CHOOSE_ALCHEMY || choiceMode == CHOOSE_FLOOR || choiceMode == CHOOSE_STATUS) {
        choiceTap(mp(e));
        return;
    }
    if (missileRect.contains(mp(e))) {
        quickThrow();
        return;
    }
    if (floorRect.contains(mp(e))) {
        stopTravel(QString());
        if (exploring) stopExplore(QString());
        openChoice(CHOOSE_FLOOR);
        return;
    }
    if (soundRect.contains(mp(e))) {
        if (g_audio) {
            g_audio->setLevel((g_audio->level() + 1) % 4);     // off -> low -> medium -> loud
            if (g_audio->level() > 0) playSound(SND_CLICK);
            QFile vf(savePath() + QString::fromLatin1(".vol"));
            if (vf.open(QIODevice::WriteOnly)) {
                vf.putChar((char)('0' + g_audio->level()));
                vf.close();
            }
        }
        return;
    }
    if (quitRect.contains(mp(e))) {
        saveGame();
        qApp->quit();
        return;
    }
    if (choiceMode) {
        choiceTap(mp(e));
        return;
    }
    if (invOpen) {
        inventoryTap(mp(e));
        return;
    }
    if (statusRect.contains(mp(e))) {
        stopTravel(QString());
        openChoice(CHOOSE_STATUS);
        return;
    }
    if (modeRect.contains(mp(e))) {
        tapTopBar();
        return;
    }
    if (dead) {
        if (deathT > 1.5f)
            newGame();
        return;
    }
    if (transT > 0.0f)
        return;
    if (fightRect.contains(mp(e))) {
        toggleAutoFight();
        return;
    }
    if (zoomInRect.contains(mp(e))) { setMapZoom(mapZoom * 1.25f); return; }
    if (zoomOutRect.contains(mp(e))) { setMapZoom(mapZoom / 1.25f); return; }
    if (bagRect.contains(mp(e))) {
        openInventory();
        return;
    }
    if (skillRect.contains(mp(e))) {
        openChoice(CHOOSE_SKILL);
        return;
    }
    if (god > 0 && godRect.contains(mp(e))) {
        godAction();
        return;
    }
    if (hasSubButton() && subRect.contains(mp(e))) {
        subAction();
        return;
    }
    if (hasClassAction() && classRect.contains(mp(e))) {
        classAction();
        return;
    }
    if (lootRect.contains(mp(e))) {
        autoLoot = !autoLoot;
        lootSkip.clear();
        lootTarget = -1;
        if (autoLoot) { stopTravel(QString()); if (exploring) stopExplore(QString()); showMessage(QString::fromUtf8("เดินเก็บไอเทมอัตโนมัติ · แตะที่ไหนก็ได้เพื่อหยุด")); }
        else { targetCell = -1; showMessage(QString::fromUtf8("หยุดเก็บไอเทม")); }
        return;
    }
    if (exploreRect.contains(mp(e))) {
        stopTravel(QString());
        if (exploring)
            stopExplore(QString::fromUtf8("หยุดสำรวจ"));
        else
            startExplore();
        return;
    }
    if (stairsRect.contains(mp(e))) {
        stopTravel(QString());
        travelToStairs();
        return;
    }
    int wx = (int)(mp(e).x() / mapZoom + camX);
    int wy = (int)(mp(e).y() / mapZoom + camY);
    if (wx < 0 || wy < 0)
        return;
    int cx = wx / TILE, cy = wy / TILE;
    if (!Level::inside(cx, cy))
        return;
    tapCell(cx + cy * Level::WIDTH);
}

void GameView::keyPressEvent(QKeyEvent* e)
{
    // N8 has no keyboard, but this helps when testing on the PC simulator
    if (e->key() == Qt::Key_Escape)
        invOpen ? closeInventory() : qApp->quit();
    else if (e->key() == Qt::Key_M)          // DCSS skills screen
        choiceMode == CHOOSE_SKILL ? (void)(choiceMode = 0) : openChoice(CHOOSE_SKILL);
    else if (e->key() == Qt::Key_I)
        invOpen ? closeInventory() : openInventory();
    else if (e->key() == Qt::Key_O)          // same keys as DCSS
        exploring ? stopExplore(QString::fromUtf8("หยุดสำรวจ")) : startExplore();
    else if (e->key() == Qt::Key_G || e->key() == Qt::Key_Greater)
        travelToStairs();
    else if (e->key() == Qt::Key_Tab)        // DCSS auto-fight key
        toggleAutoFight();
    else
        QWidget::keyPressEvent(e);
}

// ------------------------------------------------------------------ drawing

// tap the top bar: 0 clean, 1-3 = speed numbers shown + test mode 0/1/2
void GameView::tapTopBar()
{
    hudView = (hudView + 1) % 4;
    int newMode = hudView > 0 ? hudView - 1 : 0;
    if (newMode != perfMode) {
        perfMode = newMode;
        rebuildTerrainCache();
        fogHiDirty = true;
    }
    static const char* names[4] = {
        "แถบบนแบบปกติ",
        "แสดงความเร็ว · โหมด 0: หมอกนุ่ม + น้ำไหล",
        "แสดงความเร็ว · โหมด 1: หมอกขอบเหลี่ยม + น้ำไหล",
        "แสดงความเร็ว · โหมด 2: หมอกขอบเหลี่ยม + น้ำนิ่ง" };
    showMessage(QString::fromUtf8(names[hudView]));
}

void GameView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.scale(zoom(), zoom());
    p.fillRect(vrect(), Qt::black);

    if (!assetsOk) {
        p.setPen(Qt::white);
        p.drawText(vrect().adjusted(8, 8, -8, -8), Qt::AlignCenter | Qt::TextWordWrap, QString::fromUtf8("โหลดภาพไม่ได้: ") + assetDiag + assetError);
        return;
    }

    if (titleOpen) {
        drawTitle(p);
        return;
    }
    p.save();
    p.scale(mapZoom, mapZoom);
    int t0 = clock.elapsed();
    const int region = level->region() < REGIONS ? level->region() : REGIONS - 1;
    const int cx0 = (int)camX, cy0 = (int)camY;
    int firstX = cx0 / TILE - 1, firstY = cy0 / TILE - 1;
    int lastX = (cx0 + wvw()) / TILE + 1, lastY = (cy0 + wvh()) / TILE + 1;
    if (firstX < 0) firstX = 0;
    if (firstY < 0) firstY = 0;
    if (lastX >= Level::WIDTH) lastX = Level::WIDTH - 1;
    if (lastY >= Level::HEIGHT) lastY = Level::HEIGHT - 1;

    // water texture under the tiles, slowly flowing (only where seen)
    if (perfMode != 2 || !cacheOk) {
        const QPixmap& wp = water[region].pix;
        const int wsz = wp.width();
        int flow = ((int)(waterT * 8.0f)) % wsz;
        for (int y = firstY; y <= lastY; y++) {
            for (int x = firstX; x <= lastX; x++) {
                int c = x + y * Level::WIDTH;
                if (!level->water[c] || !(level->visited[c] || level->mapped[c]))
                    continue;
                QPoint off(((x * TILE) % wsz + wsz - flow) % wsz, ((y * TILE) + flow) % wsz);
                p.drawTiledPixmap(QRect(x * TILE - cx0, y * TILE - cy0, TILE, TILE), wp, off);
            }
        }
    }
    int t1 = clock.elapsed();

    // terrain: one blit from the cache, or tile by tile if the cache failed
    if (cacheOk) {
        QRect src(cx0, cy0, wvw(), wvh());
        QRect inside = src.intersected(terrainCache.rect());
        if (!inside.isEmpty())
            p.drawPixmap(inside.x() - cx0, inside.y() - cy0, terrainCache,
                         inside.x(), inside.y(), inside.width(), inside.height());
    } else {
        for (int y = firstY; y <= lastY; y++)
            for (int x = firstX; x <= lastX; x++)
                tiles[region].draw(p, x * TILE - cx0, y * TILE - cy0, level->map[x + y * Level::WIDTH]);
    }

    // target marker
    if (targetCell >= 0) {
        p.setPen(QColor(255, 220, 80));
        p.setBrush(Qt::NoBrush);
        p.drawRect((targetCell % Level::WIDTH) * TILE - cx0 + 1,
                   (targetCell / Level::WIDTH) * TILE - cy0 + 1, TILE - 3, TILE - 3);
    }

    drawPlants(p, cx0, cy0);
    // items on the floor (remembered ones too; the fog dims them)
    drawHeaps(p, cx0, cy0);
    if (level->shopKeeper >= 0 && knownCell(level->shopKeeper)) {
        static const int KF[9] = { 1, 1, 1, 1, 1, 0, 0, 0, 0 };
        int f = KF[(int)(keeperT * 10) % 9];
        int c = level->shopKeeper;
        keeperSheet.draw(p, (c % Level::WIDTH) * TILE + (TILE - keeperSheet.frameW()) / 2 - cx0,
                         (c / Level::WIDTH + 1) * TILE - keeperSheet.frameH() - cy0, f);
    }

    // monsters (only those you can see)
    drawMobs(p, cx0, cy0);
    drawNpcs(p, cx0, cy0);
    drawClouds(p, cx0, cy0);

    // hero
    int hx, hy;
    heroPixel(hx, hy);
    if (invisT > 0) p.setOpacity(0.4);
    heroSheet.draw(p, hx - cx0, hy - cy0 - (levitateT > 0 ? 6 : 0), hero.anim.frame()
                   + 21 * (isArmor(armor.kind) ? itemInfo(armor.kind).tier : 0), hero.flip);
    p.setOpacity(1.0);

    // leaves (shrinking squares)
    for (int i = 0; i < leaves.size(); i++) {
        const Leaf& l = leaves[i];
        int c = (int)(l.x / TILE) + (int)(l.y / TILE) * Level::WIDTH;
        if (c < 0 || c >= Level::LENGTH || !fov[c])
            continue;
        int sz = (int)(l.size * l.t / l.life + 0.5f);
        if (sz < 1) continue;
        p.fillRect((int)l.x - sz / 2 - cx0, (int)l.y - sz / 2 - cy0, sz, sz, l.c);
    }

    // search: a yellow square around the hero that fades out
    if (searchT > 0.0f) {
        int a = (int)(255 * searchT / 0.6f);
        p.setPen(QPen(QColor(255, 230, 120, a), 2));
        p.setBrush(Qt::NoBrush);
        p.drawRect((hero.x - 1) * TILE - cx0 + 2, (hero.y - 1) * TILE - cy0 + 2, TILE * 3 - 4, TILE * 3 - 4);
    }
    int t2 = clock.elapsed();

    // fog of war: the 34x34 fog picture (1 pixel per cell + black border)
    // stretched over the part of the floor that is on screen
    drawFog(p);
    drawZaps(p, cx0, cy0);
    drawAltar(p, cx0, cy0);
    drawEffectsOverlay(p, cx0, cy0);
    drawFloats(p, cx0, cy0);
    int t3 = clock.elapsed();

    p.restore();
    warmText();
    drawHud(p);
    if (invOpen)
        drawInventory(p);
    if (dead)
        drawDeath(p);
    if (choiceMode && !dead)
        drawChoice(p);

    if (transT > 0.0f) {
        int a = (int)(255 * transT / 0.5f);
        if (a > 255) a = 255;
        p.fillRect(vrect(), QColor(0, 0, 0, a));
    }
    int t4 = clock.elapsed();

    tWater += t1 - t0; tFloor += t2 - t1; tFog += t3 - t2; tHud += t4 - t3;

    // fps counter + average ms per frame for each part
    frames++;
    int now = clock.elapsed();
    if (now - fpsMs >= 1000) {
        int n = frames > 0 ? frames : 1;
        fps = frames * 1000 / (now - fpsMs);
        sWater = tWater * 10 / n; sFloor = tFloor * 10 / n; sFog = tFog * 10 / n;
        sHud = tHud * 10 / n; sLogic = tLogic * 10 / n;     // tenths of ms
        sSteps = stepCount;
        sFogBuilds = fogBuilds;
        fogBuilds = 0;
        tWater = tFloor = tFog = tHud = tLogic = 0;
        stepCount = 0;
        frames = 0;
        fpsMs = now;
    }
}

// Text is drawn once into a pixmap and reused until it changes:
// Thai text shaping every frame is slow on the N8.
// Thai has no spaces between words and the phone's text engine has no word breaker for it,
// so a long run would overflow its box. Wrap by hand: break at a space when there is one,
// otherwise between characters, but never before a vowel/tone mark or after a leading vowel.
static bool thaiNoBreakBefore(QChar c)
{
    ushort u = c.unicode();
    return u == 0x0E31 || (u >= 0x0E34 && u <= 0x0E3A) || (u >= 0x0E47 && u <= 0x0E4E) || u == 0x0E30 || u == 0x0E32
        || u == 0x0E33 || u == 0x0E45 || u == 0x0E2F || u == 0x0E46 || u == 0x200B;
}
static bool thaiNoBreakAfter(QChar c)
{
    ushort u = c.unicode();
    return u >= 0x0E40 && u <= 0x0E44;
}

static QString wrapText(const QString& s, const QFontMetrics& fm, int w)
{
    // Thai text shaping is slow on the phone, so measure with a binary search (a few
    // calls per line) instead of one call per character.
    QString out;
    int n = s.size(), start = 0;
    while (start < n) {
        // a hard line break
        int nl = s.indexOf(QChar('\n'), start);
        int end = nl < 0 ? n : nl;
        if (PD_TEXTW(fm, s.mid(start, end - start)) <= w) {
            out += s.mid(start, end - start);
            if (nl < 0) break;
            out += QChar('\n');
            start = nl + 1;
            continue;
        }
        // largest count of characters that still fits
        int lo = 1, hi = end - start;
        while (lo < hi) {
            int mid = (lo + hi + 1) / 2;
            if (PD_TEXTW(fm, s.mid(start, mid)) <= w) lo = mid; else hi = mid - 1;
        }
        int cut = start + lo;                          // break before s[cut]
        int sp = s.lastIndexOf(QChar(' '), cut - 1);
        if (sp > start && sp >= start + lo / 3) {
            cut = sp;                                   // prefer a space
        } else {
            while (cut > start + 1 && (thaiNoBreakBefore(s[cut]) || thaiNoBreakAfter(s[cut - 1])))
                cut--;
        }
        out += s.mid(start, cut - start) + QChar('\n');
        start = cut;
        if (start < n && s[start] == QChar(' ')) start++;
    }
    return out;
}

QPixmap GameView::textPixmap(const QString& s, const QColor& c, int w, int hgt, int px, bool bold, int align,
                             bool shadow)
{
    QString key = QString("%1|%2|%3|%4|%5|%6|%7|").arg(c.rgba()).arg(w).arg(hgt).arg(px).arg(bold ? 1 : 0)
                      .arg(align).arg(shadow ? 1 : 0) + s;
    QHash<QString, QPixmap>::const_iterator it = textCache.constFind(key);
    if (it != textCache.constEnd())
        return it.value();
    if (textCache.size() > 400)
        textCache.clear();
    QPixmap pm(w, hgt);
    pm.fill(Qt::transparent);
    QPainter tp(&pm);
    QFont f = font();
    f.setPixelSize(px);
    f.setBold(bold);
    tp.setFont(f);
    QString txt = s;
    if (align & Qt::TextWordWrap) {
        txt = wrapText(s, tp.fontMetrics(), w - 2);
        align &= ~Qt::TextWordWrap;
    }
    if (shadow) {
        tp.setPen(Qt::black);
        tp.drawText(QRect(1, 1, w, hgt), align, txt);
    }
    tp.setPen(c);
    tp.drawText(QRect(0, 0, w, hgt), align, txt);
    tp.end();
    textCache.insert(key, pm);
    return pm;
}

// Every distinct string is shaped once and kept (the slot number is no longer
// needed; a single slot used to be thrown away at every message change).
void GameView::drawCachedText(QPainter& p, int, const QRect& r, const QString& s,
                              const QColor& c, int px, bool bold, int align)
{
    p.drawPixmap(r.topLeft(), textPixmap(s, c, r.width(), r.height(), px, bold, align, false));
}

static QString tenths(int v)
{
    return QString("%1.%2").arg(v / 10).arg(v % 10);
}

void GameView::drawHud(QPainter& p)
{
    if (!invOpen && !choiceMode) {
        zoomInRect = QRect(vw() - 46, vh() / 2 - 50, 40, 40);
        zoomOutRect = QRect(vw() - 46, vh() / 2 + 6, 40, 40);
        p.setPen(QColor(255, 255, 255, 200));
        p.setBrush(QColor(0, 0, 0, 120));
        p.drawRect(zoomInRect);
        p.drawRect(zoomOutRect);
        p.drawLine(zoomInRect.center().x() - 10, zoomInRect.center().y(), zoomInRect.center().x() + 10, zoomInRect.center().y());
        p.drawLine(zoomInRect.center().x(), zoomInRect.center().y() - 10, zoomInRect.center().x(), zoomInRect.center().y() + 10);
        p.drawLine(zoomOutRect.center().x() - 10, zoomOutRect.center().y(), zoomOutRect.center().x() + 10, zoomOutRect.center().y());
        p.setBrush(Qt::NoBrush);
    } else {
        zoomInRect = zoomOutRect = QRect();
    }
    // top bar: HP bar | floor + level | fps | quit
    p.fillRect(0, 0, vw(), 34, QColor(0, 0, 0, 150));
    modeRect = QRect(150, 0, vw() - 220, 40);
    statusRect = QRect(0, 0, 148, 40);
    {
        const int bw = 136;
        p.fillRect(6, 5, bw, 18, QColor(90, 20, 20));
        int hpw = heroHT > 0 ? bw * heroHP / heroHT : 0;
        QColor hc = heroHP * 3 < heroHT ? QColor(220, 50, 35) : QColor(50, 160, 60);
        p.fillRect(6, 5, hpw, 18, hc);
        p.fillRect(6, 25, bw, 4, QColor(60, 50, 20));
        p.fillRect(6, 25, bw * heroExp / heroMaxExp(), 4, QColor(255, 220, 90));
        drawCachedText(p, 5, QRect(6, 5, bw, 18), QString("%1/%2").arg(heroHP).arg(heroHT),
                       Qt::white, 14, true, Qt::AlignCenter);
    }
    drawCachedText(p, 0, QRect(152, 0, 260, 34),
                   QString::fromUtf8("ชั้น %1 · เลเวล %2 · ทอง %3").arg(depth).arg(heroLvl).arg(gold),
                   QColor(255, 230, 160), 16, true, Qt::AlignVCenter | Qt::AlignLeft);
    drawCachedText(p, 10, QRect(vw() - 262, 0, 80, 34), QString("%1 fps").arg(fps),
                   QColor(150, 150, 150), 12, false, Qt::AlignVCenter | Qt::AlignRight);

    // G: travel to another floor
    floorRect = QRect(vw() - 172, 0, 56, 44);
    p.fillRect(QRect(vw() - 168, 3, 52, 28), travelDepth > 0 ? QColor(150, 110, 20, 230) : QColor(60, 80, 60, 220));
    drawCachedText(p, 5, QRect(vw() - 168, 3, 52, 28),
                   travelDepth > 0 ? QString::fromUtf8("→%1").arg(travelDepth) : QString::fromUtf8("ไปชั้น"),
                   Qt::white, 14, true, Qt::AlignCenter);

    // sound on/off (next to the fps counter)
    soundRect = QRect(vw() - 112, 0, 52, 44);
    {
        int lv = g_audio ? g_audio->level() : 0;
        bool on = lv > 0;
        static const char* LV[4] = { "เงียบ", "เบา", "กลาง", "ดัง" };
        p.fillRect(QRect(vw() - 108, 3, 44, 28), on ? QColor(40, 90, 120, 220) : QColor(70, 70, 70, 220));
        drawCachedText(p, 40 + lv, QRect(vw() - 108, 3, 44, 28), QString::fromUtf8(LV[lv]),
                       on ? Qt::white : QColor(170, 170, 170), 15, true, Qt::AlignCenter);
    }

    // quit button (top-right)
    quitRect = QRect(vw() - 60, 0, 60, 44);
    p.fillRect(QRect(vw() - 52, 3, 46, 28), QColor(120, 30, 30, 220));
    drawCachedText(p, 1, QRect(vw() - 52, 3, 46, 28), QString::fromUtf8("ออก"), Qt::white, 18, true,
                   Qt::AlignCenter);

    // speed numbers, only when switched on (tap the top bar)
    if (hudView > 0) {
        QString st = QString::fromUtf8("โหมด %1 · ms น้ำ %2 พื้น %3 หมอก %4 อักษร %5 คิด %6 · ก้าว %7 · ส.หมอก %8")
            .arg(perfMode).arg(tenths(sWater)).arg(tenths(sFloor)).arg(tenths(sFog)).arg(tenths(sHud))
            .arg(tenths(sLogic)).arg(sSteps).arg(sFogBuilds);
        p.fillRect(0, 34, vw(), 20, QColor(0, 0, 0, 130));
        drawCachedText(p, 11, QRect(8, 34, vw() - 16, 20), st, QColor(200, 200, 140), 12, false,
                       Qt::AlignVCenter | Qt::AlignLeft);
    }

    // action buttons (bottom-right, above the message line)
    int enemies = visibleEnemies();
    fightRect = QRect(vw() - 294, vh() - 84, 92, 52);
    p.fillRect(fightRect.adjusted(2, 2, -2, -2),
               autoFight ? QColor(170, 90, 20, 230) : enemies > 0 ? QColor(150, 30, 30, 220) : QColor(60, 60, 60, 170));
    drawCachedText(p, 6, fightRect,
                   autoFight ? QString::fromUtf8("หยุดสู้") : enemies > 0 ? QString::fromUtf8("สู้ (%1)").arg(enemies)
                                                                           : QString::fromUtf8("สู้"),
                   enemies > 0 || autoFight ? Qt::white : QColor(150, 150, 150), 18, true, Qt::AlignCenter);
    bagRect = QRect(4, vh() - 84, 92, 52);
    p.fillRect(bagRect.adjusted(2, 2, -2, -2), QColor(110, 80, 40, 220));
    drawCachedText(p, 19, bagRect, QString::fromUtf8("กระเป๋า"), Qt::white, 18, true, Qt::AlignCenter);
    skillRect = QRect(98, vh() - 84, 92, 52);
    p.fillRect(skillRect.adjusted(2, 2, -2, -2), QColor(80, 60, 110, 220));
    drawCachedText(p, 20, skillRect, QString::fromUtf8("สกิล"), Qt::white, 18, true, Qt::AlignCenter);
    if (hasClassAction()) {
        classRect = QRect(192, vh() - 84, 92, 52);
        bool ready = heroClass == 3 || wandCharges > 0;
        p.fillRect(classRect.adjusted(2, 2, -2, -2), ready ? QColor(40, 90, 120, 230) : QColor(60, 60, 60, 170));
        QString lab = heroClass == 1 ? QString::fromUtf8("ไม้เวท %1/3").arg(wandCharges)
                                     : QString::fromUtf8("บูมเมอแรง");
        drawCachedText(p, 21, classRect, lab, ready ? Qt::white : QColor(150, 150, 150), 16, true, Qt::AlignCenter);
    } else {
        classRect = QRect();
    }
    if (hasSubButton()) {
        subRect = QRect(192, vh() - (hasClassAction() ? 140 : 84), 92, 52);
        bool ready = subReady();
        p.fillRect(subRect.adjusted(2, 2, -2, -2), ready ? QColor(130, 50, 40, 235) : QColor(60, 60, 60, 170));
        drawCachedText(p, 41, subRect, subLabel(), ready ? Qt::white : QColor(170, 170, 170), 15, true, Qt::AlignCenter);
    } else {
        subRect = QRect();
    }
    lootRect = QRect(5, vh() - 142, 88, 50);
    p.fillRect(lootRect.adjusted(2, 2, -2, -2), autoLoot ? QColor(40, 120, 60, 235) : QColor(60, 60, 60, 190));
    drawCachedText(p, 42 + (autoLoot ? 1 : 0), lootRect, autoLoot ? QString::fromUtf8("เก็บของ: เปิด") : QString::fromUtf8("เก็บของ"),
                   Qt::white, 14, true, Qt::AlignCenter);
    // quick throw: the first thrown weapon in the pack at the nearest enemy
    missileRect = QRect();
    {
        int mk = -1;
        for (int i = 0; i < bag.size(); i++)
            if (isMissile(bag[i].kind)) { mk = i; break; }
        if (mk >= 0 && visibleEnemies() > 0) {
            missileRect = QRect(vw() - 118, vh() - 142, 112, 50);
            p.fillRect(missileRect.adjusted(2, 2, -2, -2), QColor(120, 70, 30, 225));
            drawCachedText(p, 25, QRect(missileRect.left(), missileRect.top() + 2, missileRect.width(), 24),
                           QString::fromUtf8("ปา") + QString::fromUtf8(itemInfo(bag[mk].kind).name), Qt::white, 14, true, Qt::AlignCenter);
            drawCachedText(p, 26, QRect(missileRect.left(), missileRect.top() + 24, missileRect.width(), 22),
                           QString("x%1").arg(bag[mk].quantity), QColor(255, 230, 140), 14, true, Qt::AlignCenter);
        }
    }
    if (god > 0) {
        godRect = QRect(288, vh() - 84, 56, 52);
        bool ok = piety >= godCost(god);
        p.fillRect(godRect.adjusted(2, 2, -2, -2), godT > 0 ? QColor(150, 60, 30, 235) : ok ? QColor(100, 70, 130, 235) : QColor(60, 60, 60, 170));
        drawCachedText(p, 22, QRect(godRect.left(), godRect.top() + 4, godRect.width(), 24), godName(god),
                       ok ? Qt::white : QColor(150, 150, 150), 13, true, Qt::AlignCenter);
        drawCachedText(p, 23, QRect(godRect.left(), godRect.top() + 26, godRect.width(), 22),
                       QString("%1/%2").arg(piety).arg(godCost(god)), QColor(255, 230, 140), 13, true, Qt::AlignCenter);
    } else {
        godRect = QRect();
    }
    exploreRect = QRect(vw() - 196, vh() - 84, 92, 52);
    stairsRect  = QRect(vw() - 98, vh() - 84, 92, 52);
    p.fillRect(exploreRect.adjusted(2, 2, -2, -2), exploring ? QColor(150, 110, 20, 220) : QColor(40, 70, 110, 210));
    drawCachedText(p, 3, exploreRect, exploring ? QString::fromUtf8("หยุด") : QString::fromUtf8("สำรวจ"),
                   Qt::white, 18, true, Qt::AlignCenter);
    bool stairsKnown = knownCell(level->exit);
    p.fillRect(stairsRect.adjusted(2, 2, -2, -2), stairsKnown ? QColor(40, 100, 60, 210) : QColor(60, 60, 60, 170));
    drawCachedText(p, 4, stairsRect, QString::fromUtf8("บันได"),
                   stairsKnown ? Qt::white : QColor(150, 150, 150), 18, true, Qt::AlignCenter);

    // bottom line: message, or the hint
    p.fillRect(0, vh() - 26, vw(), 26, QColor(0, 0, 0, 130));
    QString text;
    QColor col;
    if (messageT > 0.0f) {
        col = QColor(255, 255, 140);
        text = message;
    } else {
        col = QColor(200, 200, 200);
        int c = hero.cell();
        if (!hero.moving() && c == level->exit)
            text = QString::fromUtf8("แตะตัวละครเพื่อลงบันได");
        else if (!hero.moving() && c == level->entrance && depth > 1)
            text = QString::fromUtf8("แตะตัวละครเพื่อขึ้นบันได");
        else
            text = QString::fromUtf8("แตะพื้น = เดิน · แตะศัตรู = ตี · สู้ = ตีตัวใกล้สุด · แตะตัวละคร = ค้นหา/รอ");
    }
    drawCachedText(p, 2, QRect(0, vh() - 26, vw(), 26), text, col, 15, false, Qt::AlignCenter);
}

void GameView::closeEvent(QCloseEvent* e)
{
    if (!(titleOpen && !hasSave))
        saveGame();
    QWidget::closeEvent(e);
}

void GameView::heroToIdle()
{
    hero.anim.restart(&heroIdle);
}


// ------------------------------------------------------------------ G: travel to a floor

void GameView::stopTravel(const QString& why)
{
    if (travelDepth <= 0)
        return;
    travelDepth = 0;
    travelTries = 0;
    if (!why.isEmpty())
        showMessage(why);
}

// called every frame: when the hero stands idle, take the next step of the trip
void GameView::travelStep()
{
    if (travelDepth <= 0 || dead || choiceMode || pendThrow || transT > 0.0f)
        return;
    if (hero.moving() || heroBusyT > 0.0f || targetCell >= 0 || attackTarget >= 0 || autoFight || exploring)
        return;
    if (depth == travelDepth) {
        showMessage(QString::fromUtf8("ถึงชั้น %1 แล้ว").arg(depth));
        travelDepth = 0;
        return;
    }
    if (visibleEnemies() > 0) {
        stopTravel(QString::fromUtf8("เจอศัตรู! หยุดเดินทาง"));
        return;
    }
    if (poisonT > 0 || burnT > 0 || heroHP * 3 < heroHT) {
        stopTravel(QString::fromUtf8("สภาพไม่พร้อม · หยุดเดินทาง"));
        return;
    }
    if (travelTries > 6) {
        stopTravel(QString::fromUtf8("ไปต่อไม่ได้ · หยุดเดินทาง"));
        return;
    }
    bool down = travelDepth > depth;
    int goal = down ? level->exit : level->entrance;
    if (down && level->map[goal] == Terrain::LOCKED_EXIT && keySkel <= 0) {
        stopTravel(QString::fromUtf8("ทางออกถูกล็อก · ต้องปราบเจ้าของชั้นนี้ก่อน"));
        return;
    }
    if (!down && (level->bossState & Level::ST_SEALED)) {
        stopTravel(QString::fromUtf8("ทางขึ้นถูกผนึกอยู่"));
        return;
    }
    if (!knownCell(goal)) {                // do not know where the stairs are yet: look around
        if (travelTries > 3) {
            stopTravel(QString::fromUtf8("ยังหาบันไดไม่เจอ · หยุดเดินทาง"));
            return;
        }
        travelTries++;
        startExplore();
        if (!exploring)
            stopTravel(QString());
        return;
    }
    int old = depth;
    if (hero.cell() == goal) {             // standing on the stairs already
        arrived(false);
    } else {
        travelTries++;
        targetCell = goal;
        manualCam = false;
    }
    if (depth != old)
        travelTries = 0;
}

// ------------------------------------------------------------------ god altar

// one altar on some floors: a statue in the open, found by exploring
void GameView::placeAltar()
{
    static const int ALTAR_DEPTHS[] = { 2, 4, 7, 9, 12, 14, 17, 19, 22, 24, 0 };
    bool ok = false;
    for (int i = 0; ALTAR_DEPTHS[i]; i++)
        if (ALTAR_DEPTHS[i] == depth) ok = true;
    if (!ok || level->bossLayout)
        return;
    QList<int> cand;
    for (int c = 0; c < Level::LENGTH; c++) {
        if (level->map[c] != Terrain::EMPTY || c == level->entrance || c == level->exit)
            continue;
        int x = c % Level::WIDTH, y = c / Level::WIDTH;
        if (x < 2 || y < 2 || x > Level::WIDTH - 3 || y > Level::HEIGHT - 3)
            continue;
        bool open = true;
        for (int dy = -1; dy <= 1 && open; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int q = c + dx + dy * Level::WIDTH;
                if (level->map[q] != Terrain::EMPTY && level->map[q] != Terrain::GRASS && level->map[q] != Terrain::EMPTY_DECO) { open = false; break; }
            }
        if (open) cand << c;
    }
    if (cand.isEmpty())
        return;
    int c = cand[Random::Int(cand.size())];
    level->set(c, Terrain::STATUE_SP);
    level->altar = c;
    level->buildFlagMaps();
}

void GameView::useAltar()
{
    autoFight = false;
    altarMode = true;
    openChoice(CHOOSE_GOD);
}

// a slow pulsing mark over the altar so it is easy to spot
void GameView::drawAltar(QPainter& p, int cx0, int cy0)
{
    if (level->altar < 0 || !(level->visited[level->altar] || level->mapped[level->altar]))
        return;
    int c = level->altar;
    int x = (c % Level::WIDTH) * TILE - cx0, y = (c / Level::WIDTH) * TILE - cy0;
    if (x < -TILE || y < -TILE || x > vw() || y > vh())
        return;
    float t = clock.elapsed() / 1000.0f;
    int a = 70 + (int)(60 * (0.5f + 0.5f * __builtin_sinf(t * 3.0f)));
    p.fillRect(x + 4, y + 4, TILE - 8, TILE - 8, QColor(180, 130, 255, a));
    drawCachedText(p, 6, QRect(x - 20, y - 18, TILE + 40, 18), QString::fromUtf8("แท่นบูชา"), QColor(220, 190, 255), 13, true, Qt::AlignCenter);
}

// a pot to brew seeds in, on some floors: like the altar a tile in an open room
void GameView::placePot()
{
    static const int POT_DEPTHS[] = { 3, 6, 8, 11, 13, 16, 18, 21, 23, 0 };
    bool ok = false;
    for (int i = 0; POT_DEPTHS[i]; i++)
        if (POT_DEPTHS[i] == depth) ok = true;
    if (!ok || level->bossLayout)
        return;
    QList<int> cand;
    for (int c = 0; c < Level::LENGTH; c++) {
        if (level->map[c] != Terrain::EMPTY || c == level->entrance || c == level->exit || c == level->altar)
            continue;
        int x = c % Level::WIDTH, y = c / Level::WIDTH;
        if (x < 2 || y < 2 || x > Level::WIDTH - 3 || y > Level::HEIGHT - 3)
            continue;
        bool open = true;
        for (int dy = -1; dy <= 1 && open; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int q = c + dx + dy * Level::WIDTH;
                if (level->map[q] != Terrain::EMPTY && level->map[q] != Terrain::GRASS && level->map[q] != Terrain::EMPTY_DECO) { open = false; break; }
            }
        if (open) cand << c;
    }
    if (cand.isEmpty())
        return;
    level->set(cand[Random::Int(cand.size())], Terrain::ALCHEMY);
    level->buildFlagMaps();
}
