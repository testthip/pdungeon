// gameview.h - game screen: dungeon, hero, fog of war, stairs.
// No Q_OBJECT / moc: everything is done through virtual overrides.
#ifndef GAMEVIEW_H
#define GAMEVIEW_H

#include <QWidget>
#include <QPixmap>
#include <QImage>
#include <QtCore/QTime>
#include <QtCore/QElapsedTimer>

// Qt4 / Qt5 / Qt6 compatibility helpers
#include <QtCore/QtGlobal>
#if QT_VERSION >= 0x050B00
#define PD_TEXTW(fm, s) ((fm).horizontalAdvance(s))
#else
#define PD_TEXTW(fm, s) ((fm).width(s))
#endif
#if QT_VERSION >= 0x050D00
#define PD_LSWAP(l, a, b) ((l).swapItemsAt((a), (b)))
#else
#define PD_LSWAP(l, a, b) ((l).swap((a), (b)))
#endif

#include <QtCore/QPoint>
#include <QtCore/QRect>
#include <QtCore/QString>
#include <QtCore/QVector>
#include <QtCore/QList>
#include <QtCore/QHash>
#include "audio.h"
#include <QColor>

#include "sheet.h"
#include "level.h"
#include "mob.h"
#include "audio.h"
#include "item.h"

// number that floats up from a creature (damage, "dodge", exp)
struct Zap { int from, to; QColor color; float t; };

struct FloatText
{
    float x, y;          // world pixels
    QString s;
    QColor c;
    float t;             // seconds left
};

// A creature standing on the map (hero now, mobs in M2)
struct Actor
{
    int x, y;            // cell
    int fromX, fromY;    // cell it is walking from
    float moveT;         // 0..1 progress of the current step (1 = standing)
    bool flip;           // facing left
    AnimPlayer anim;

    Actor() : x(0), y(0), fromX(0), fromY(0), moveT(1.0f), flip(false) {}
    bool moving() const { return moveT < 1.0f; }
    int cell() const { return x + y * Level::WIDTH; }
    void place(int c) { x = fromX = c % Level::WIDTH; y = fromY = c / Level::WIDTH; moveT = 1.0f; }
};

// falling leaf from trampled grass (LeafParticle.java), world pixels
struct Leaf
{
    float x, y, vx, vy, size, t, life;
    QColor c;
};

class GameView : public QWidget
{
public:
    explicit GameView(QWidget* parent = 0);
    ~GameView();

    // for testing on the PC: jump to a depth / walk somewhere
    void debugEnter(int depth) { enterLevel(depth, true); }
    void debugTapCell(int cell);
    void debugExplore() { startExplore(); }
    void debugTick(float dt) { tick(dt); }
    bool isExploring() const { return exploring; }
    Level* currentLevel() { return level; }
    int heroCell() const { return hero.cell(); }
    int debugMobCount() const { return mobsByDepth[depth].size(); }
    int heroHPNow() const { return heroHP; }
    bool isDead() const { return dead; }
    void debugAutoFight() { toggleAutoFight(); }
    void debugTapMob() { Mob* m = nearestVisibleEnemy(); if (m) tapCell(m->pos); }
    void debugWakeAll() { QVector<Mob>& v = mobs(); for (int i = 0; i < v.size(); i++) { v[i].state = MS_HUNTING; v[i].target = hero.cell(); } }
    void debugPutMobNextToHero(int type);
    int debugGold() const { return gold; }
    int debugBagSize() const { return bag.size(); }
    int debugHeapCount() { return heaps().size(); }
    void debugOpenInv() { openInventory(); }
    int debugEnemies() { return visibleEnemies(); }
    bool debugIsFighting() const { return autoFight; }
    bool debugBusy() const { return hero.moving() || targetCell >= 0 || attackTarget >= 0 || heroBusyT > 0.0f; }
    void debugStairs() { travelToStairs(); }
    QString debugMsg() const { return message; }
    int debugTarget() const { return targetCell; }
    int debugAttack() const { return attackTarget; }
    QString debugStats() const { return QString("lvl %1 kills %2 turns %3").arg(heroLvl).arg(kills).arg(turns); }

protected:
    void paintEvent(QPaintEvent* e);
    // Virtual canvas: on a narrow (portrait) screen the whole UI is drawn zoomed out so the
    // old landscape layout still fits. Landscape / wide screens: zoom 1.
    float zoom() const { int w = QWidget::width(); return w < 600 ? w / 600.0f : 1.0f; }
    int vw() const { return (int)(QWidget::width() / zoom() + 0.999f); }
    int vh() const { return (int)(QWidget::height() / zoom() + 0.999f); }
    QRect vrect() const { return QRect(0, 0, vw(), vh()); }
    QPoint mp(QMouseEvent* e) const;
    // map zoom (pinch / +- buttons): world is drawn scaled by mapZoom
    float mapZoom;
    int wvw() const { return (int)(vw() / mapZoom + 0.999f); }
    int wvh() const { return (int)(vh() / mapZoom + 0.999f); }
    void setMapZoom(float z);
    QRect zoomInRect, zoomOutRect;
    bool pinching;
    float pinchStartDist, pinchStartZoom;
    bool event(QEvent* e);
    void mousePressEvent(QMouseEvent* e);
    void mouseMoveEvent(QMouseEvent* e);
    void mouseReleaseEvent(QMouseEvent* e);
    void timerEvent(QTimerEvent* e);
    void keyPressEvent(QKeyEvent* e);

private:
    enum { SCALE = 2, TILE = 16 * SCALE, REGIONS = 5 };

    void loadAssets();
    void tick(float dt);
    void enterLevel(int newDepth, bool descending);
    void tapCell(int cell);
    void stepHero();
    void arrived(bool fromTap);
    void search();
    void updateFov();
    void rebuildTerrainCache();
    void redrawCacheCell(int cell);
    void rebuildFog();
    void trample(int cell);
    void rebuildFogHi(int wx, int wy, int ww, int wh);
    void drawFog(QPainter& p);
    void setCell(int cell, int terrain);
    void heroPixel(int& px, int& py) const;
    void followHero(float dt, bool snap);
    void clampCamera();
    void showMessage(const QString& s);
    void drawHud(QPainter& p);
    void drawCachedText(QPainter& p, int slot, const QRect& r, const QString& s,
                        const QColor& c, int px, bool bold, int align);
    void tapTopBar();
    QRect testCellRect(int i) const;
    void warpHero(int cell);
    void warpToBoss();
    void warmText();             // pre-shape Thai strings a little each frame
    QPixmap textPixmap(const QString& s, const QColor& c, int w, int hgt, int px, bool bold, int align, bool shadow);

    // auto-explore / travel (ideas from Dungeon Crawl Stone Soup)
    void startExplore();
    void stopExplore(const QString& why);
    int  findFrontier();
    void travelToStairs();
    bool knownCell(int c) const { return level->visited[c] || level->mapped[c]; }

    // M2: monsters, turns, combat (combat.cpp)
    void newGame();
    QVector<Mob>& mobs() { return mobsByDepth[depth]; }
    void spawnMobs();
    Mob* mobAt(int cell);
    Mob* mobById(int id);
    Mob* nearestVisibleEnemy();
    int  visibleEnemies();
    void heroSpend(float time);
    void mobsAct();
    void mobAct(Mob& m);
    bool mobMoveToward(Mob& m, int to);
    void mobStepTo(Mob& m, int cell);
    void mobAttack(Mob& m);
    void heroAttack(Mob& m);
    void damageHero(int dmg, int killer);
    void damageMob(Mob& m, int dmg);
    void killMob(Mob& m);
    void gainExp(int exp);
    void heroDie(int killer);
    void interruptHero();
    void makeNoise(int cell, int radius);
    void checkNewEnemies(bool canStop);
    void toggleAutoFight();
    void autoFightStep();
    void heroNextAction();
    int  randomDestination();
    int  randomRespawnCell();
    int  maxMobs() const { return 2 + depth % 5 + 1; }
    int  heroMaxExp() const { return 5 + heroLvl * 5; }
    void addFloat(int cell, const QString& s, const QColor& c);
    void drawMobs(QPainter& p, int cx0, int cy0);
    void drawFloats(QPainter& p, int cx0, int cy0);
    void drawDeath(QPainter& p);

    // M3a: items, heaps, inventory (inventory.cpp)
    QList<Heap>& heaps() { return heapsByDepth[depth]; }
    void spawnItems();
    Heap* heapAt(int cell);
    void dropItem(int cell, const Item& it);
    bool pickUp();                       // at the hero's cell; true if anything was taken
    bool bagAdd(const Item& it);
    QString itemName(const Item& it) const;
    int itemImage(const Item& it) const;
    void drawHeaps(QPainter& p, int cx0, int cy0);
    void openInventory();
    void closeInventory();
    void drawInventory(QPainter& p);
    void inventoryTap(const QPoint& pt);
    void useSelected();
    void dropSelected();
    QRect invSlotRect(int i) const;      // 0..19 bag, -1 weapon, -2 armor
    Item* slotItem(int i);
    void equipSelected();
    void unequipSelected();
    void throwSelected();
    void throwAt(int cell, int kind);
    void missileLand(int cell, int kind);
    void quickThrow();
    QRect missileRect;

    // M3b: hero numbers from equipment (combat.cpp)
    int heroAttackSkill() const;
    int heroDefenseSkill() const;
    int heroDR() const;
    float heroAttackDelay() const;
    int heroDamageRoll() const;

    // M3b: potion/scroll effects, gas clouds, buffs (effects.cpp)
    void drinkPotion(int kind);
    void readScroll(int kind);
    void applyToSelected(int slot);      // identify / upgrade target picked
    void shatter(int cell, int kind);
    void seedBlob(int type, int cell, int amount);
    void clearBlobs();
    void igniteHero();
    void igniteMob(Mob& m);
    void burnCell(int cell);
    void burningTurn();
    void drawFlames(QPainter& p, int x, int y);
    void cloudsTurn();
    void drawClouds(QPainter& p, int cx0, int cy0);
    void buffsTurn(float time);
    int  throwLanding(int target);
    void teleportHero();
    void magicMapping();
    void killerText(QString& s) const;
    void drawEffectsOverlay(QPainter& p, int cx0, int cy0);

    // M3c: hunger, plants, dew, pedestals, shop (garden.cpp)
    struct PlantSpot { int pos; int type; };       // type 0..6 = seed order
    QList<PlantSpot>& plants() { return plantsByDepth[depth]; }
    void hungerTurn(float time);
    void statusTurn();                   // once per whole turn: poison, sungrass...
    void eatFood(int kind);
    void plantSeed(int cell, int kind);
    int  plantAt(int cell) const;        // index in plants(), -1 none
    void pressPlant(int cell, Mob* m);   // something stepped on the cell
    void drawPlants(QPainter& p, int cx0, int cy0);
    void grassDrop(int cell);            // tall grass trampled: dew / seed
    bool takeDew(Item& dew);             // true: used up (not into the bag)
    void drinkDew();
    bool tryRevive();
    void placePrizes();                  // pedestal items in vaults / studies
    void setupShop();
    bool inShop(int cell) const;
    int  shopPrice(const Item& it) const { return itemPrice(it) * 5 * (depth / 5 + 1); }
    void buyHere();
    void sellSelected();
    void mobPoisonTick(Mob& m);

public:
    // M5a: monster specials (monsters.cpp)
    bool clearShot(int from, int to, bool pierce);
    bool mobWantsRanged(const Mob& m, int dist);
    void mobRanged(Mob& m);
    int  mobHitSpecial(Mob& m, int dmg);
    int  mobDamageRoll(Mob& m);
    void thiefSteal(Mob& m);
    void monkDisarm();
    void swarmSplit(Mob& m, int dmg);
    void mobDeathSpecial(Mob& m);
    // M5b: bosses
    bool bossAct(Mob& m);
    bool necroAct(Mob& m, bool sees, int dist);
    bool ripperAct(Mob& m, bool sees, int dist);
    bool ghoulAct(Mob& m);
    bool ghoulGoDown(Mob& m);
    void ghoulRevive();
    bool ghoulHost(const Mob& m);
    bool yogAct(Mob& m);
    Mob* spawnMobAt(int type, int cell);
    int  freeCellNear(int cell, int minR, int maxR);
    int  countMobs(int type) const;
    bool bossAlive() const;
    int  fistsAlive() const;
    // M5c: classes (warrior, mage, rogue, huntress)
    int  heroClass;                      // 0 warrior 1 mage 2 rogue 3 huntress
    int  wandCharges;                    // mage: wand of magic missile
    float wandAcc;
    QRect classRect;                     // HUD button for the class action
    void applyClass(int c);
    void reloadHeroSheet();
    void classAction();
    bool hasClassAction() const { return heroClass == 1 || heroClass == 3; }
    static QString className(int c);
    void spawnBoss();
    void bossStep(int cell);
    void sealStairs();
    void unsealStairs();
    void bossKeyDrop(const Mob& m);
    void autoPickKeys(int cell);
    int  keySkel, keyIron;               // boss-floor keys (not in the bag)
    void bossDamaged(Mob& m);
    void winGame();
    bool won;
    bool godMode;                          // test mode (-DTESTMODE)
    void drawTestPanel(QPainter& p);
    void testTap(const QPoint& pt);
    QRect testBtnRect() const { return QRect(6, 2, 100, 32); }
    void addZap(int from, int to, const QColor& c);
    void drawZaps(QPainter& p, int cx0, int cy0);
    QList<Zap> zaps;

    // M4: save / load (save.cpp)
    static QString savePath();
    bool saveGame();
    bool loadGame();
    void deleteSave();
    float saveAcc;                       // turns since the last autosave
    void heroToIdle();

    // M4: race, trait, skills, bones, choice screen (hero.cpp)
public:
    enum { VS_COUNT = 7, RACE_COUNT = 7, TRAIT_COUNT = 10, CLASS_COUNT = 4 };
    // DCSS-style skills: EXP flows into the skills being trained
    enum { SK_FIGHT, SK_BLADE, SK_AXE, SK_POLE, SK_UNARMED, SK_ARMOUR, SK_DODGE, SK_STEALTH, SK_THROW, SK_MAGIC, SK_COUNT };
    enum { SK_MAX = 27 };
    int skLvl[SK_COUNT], skXP[SK_COUNT], skState[SK_COUNT], skUse[SK_COUNT];
    bool autoTrain;
    static int skillNeed(int lvl);
    float skillF(int s) const;
    int weaponSkill() const;
    int aptitude(int s) const;
    void useSkill(int s, int n = 1) { skUse[s] += n; if (skUse[s] > 1000) skUse[s] = 1000; }
    void trainSkills(int exp);
    void resetSkills();
    QRect skillCellRect(int i) const;
    QRect skillAutoRect() const;
    QRect skillCloseRect() const;
    void drawSkills(QPainter& p);
    QRect skillRect;                     // HUD button
private:
    enum { CHOOSE_RACE = 1, CHOOSE_TRAIT, CHOOSE_SKILL, CHOOSE_TEST, CHOOSE_CLASS, CHOOSE_GOD, CHOOSE_FLOOR, CHOOSE_ALCHEMY, CHOOSE_SUBCLASS, CHOOSE_COMBO, CHOOSE_STATUS, CHOOSE_NPC, CHOOSE_MODE, CHOOSE_VS };
    static QString raceName(int r);
    static QString traitName(int t);
    void resetPerks();
    void applyRace(int r);
    void applyTrait(int t);
    void openChoice(int mode);
    QRect choiceRect(int i) const;
    void drawChoice(QPainter& p);
    void choiceTap(const QPoint& pt);
    void leaveBones();
    void loadBones();
    void placeBones();
    QString bonesText(int info) const;
    int race, trait;
    // M5d: gods
    int god, piety, godT, godBuff;       // god 0 = none; godBuff 1 berserk, 2 heroism
    bool godOffered;
    // M6b: subclasses (0 none, 1 Berserker 2 Gladiator 3 Battlemage 4 Warlock 5 Assassin 6 Freerunner 7 Sniper 8 Warden)
    int subClass; bool subOffer;
    int comboN; float comboT; bool comboClobber, comboParry, parryArmed;
    float ragePower; int rageState, rageShield, rageBuf, rageRecover;
    int momStacks, freerunT, freerunCD; bool movedFlag;
    int prepT; bool prepAttacked;
    int bmHits, barkT; float subAcc;
    QRect subRect;
    QRect statusRect;
    void drawStatus(QPainter& p);
    // M6c: NPCs, quests, ally
    int questState[4]; int questMobId; int npcDlg;
    bool allyOn, allyFlip; int allyPos, allyFrom, allyDepth; float allyMoveT;
    Sheet npcSheet[4];
    bool battleMode; float battleT, battleDrop;       // Battle World: one map, endless waves, random items
    int battleWave() const { return qMin(25, 1 + (int)(battleT / 120.0f)); }
    // Vampire-Survivors style: weapons that fire by themselves, upgraded on every level-up
    void vsHurt(Mob& m, int dmg, const QColor& col);
    int vsLv[VS_COUNT]; float vsCd[5]; int vsPending;
    void vsTurn(float time);
    void vsOffer();
    void vsPick(int id);
    static QString vsName(int id);
    float vsMul() const { return 1.0f + 0.15f * vsLv[6]; }
    bool autoLoot; int lootTarget; QList<int> lootSkip; QRect lootRect;
    void lootStep();
    void startBattle();
    void giveBattleKit();
    void battleTurn(float time);
    void resetNpc();
    void placeNpc();
    void openNpc();
    void npcDo(int code);
    QList<int> npcOptions() const;
    QString npcTitle() const;
    QString npcText() const;
    static QString npcActName(int c);
    static QString npcActDesc(int c);
    int seedTotal() const;
    int smithCost(bool armorSide) const;
    void allyTurn();
    void drawNpcs(QPainter& p, int cx0, int cy0);
    static bool isTrapTile(int t);
    void trapPress(int cell);
    int trapConfirm;
    int warmK;
    void warmChoiceCards();
    void resetSub();
    void setSubclass(int s);
    static QString subNameOf(int s);
    bool hasSubButton() const;
    bool subReady() const;
    QString subLabel() const;
    void subAction();
    int  subMeleeDamage(Mob& m, int dmg, bool helpless);
    void subAfterHit(int mid, int dealt);
    void subSoulHeal(int dealt);
    void subWandHit(int mid);
    int  subDamageHero(int dmg);
    bool subParry(Mob& m);
    float subStepTime() const;
    void subStep(int cell);
    int  subDefBonus() const;
    int  subDRBonus() const;
    void subTurn(float time);
    bool comboAvailable(int mv) const;
    void comboMove(int mv);
    int alchSel[3];                      // the seeds put in the alchemy pot (item kinds, -1 = empty)
    QRect alchSeedRect(int i) const;
    QRect alchSlotRect(int i) const;
    QRect alchBrewRect() const;
    QRect alchClearRect() const;
    QRect alchCloseRect() const;
    void drawAlchemy(QPainter& p);
    void alchemyTap(const QPoint& pt);
    void brewPotion();
    int  seedCount(int kind) const;
    void placePot();
    // title screen + hero select (M7c)
    bool titleOpen, hasSave;
    float titleT;
    int classSel;
    Sheet classPrev[4];
    QRect titleBtn[3];
    int titleBtnId[3];
    int titleBtnN;
    QRect classTab[4], classGoRect;
    void drawTitle(QPainter& p);
    void titleTap(const QPoint& pt);
    void drawClassSelect(QPainter& p);
    bool classSelectTap(const QPoint& pt);
    bool altarMode;                      // the god menu was opened at an altar (can change god)
    int travelDepth, travelTries;        // G: walking to another floor on its own
    QRect floorRect;
    QRect floorCellRect(int d) const;
    QRect floorCloseRect() const;
    void drawFloors(QPainter& p);
    void floorTap(const QPoint& pt);
    void travelStep();
    void stopTravel(const QString& why);
    void placeAltar();
    void useAltar();
    void drawAltar(QPainter& p, int cx0, int cy0);
    QRect godRect;
    static QString godName(int g);
    static int godCost(int g);
    void setGod(int g);
    void godAction();
    int godDmgBonus() const;
    int godDefBonus() const;
    void gainPiety(int n);
    int bonusDmg, bonusDR, critChance, stealthBonus, extraItems;
    float hungerMul, expMul, goldMul, regenTurns;
    int choiceMode;
    QList<int> choiceOpts;
    int bonesDepth, bonesInfo;
    Item bonesItem;
    enum { MAX_DEPTH = 26 };
protected:
    void closeEvent(QCloseEvent* e);
public:

    QVector<Level*> levels;      // index = depth
    Level* level;
    int depth;

    Sheet tiles[REGIONS], water[REGIONS], heroSheet;
    bool assetsOk;
    QString assetError;
    QString assetDiag;

    bool fov[Level::LENGTH];
    bool allowed[Level::LENGTH];

    QPixmap terrainCache;        // whole floor, 1024 x 1024
    bool cacheOk;
    QImage fogImg;               // 32 x 32, one pixel per cell
    QPixmap fogPix;
    // smooth fog: 16 px per cell, only for the cells around the screen,
    // rebuilt when the view changes or the camera leaves the window
    enum { FOG_RES = 8 };
    QImage fogHi;
    QPixmap fogHiPix;
    int fogWinX, fogWinY, fogWinW, fogWinH;   // window in cells
    bool fogHiDirty;
    int fogBuilds, sFogBuilds;                // rebuilds per second (HUD)

    Actor hero;
    int targetCell;              // -1 = none

    // hero numbers (Hero.java: HT 20, attackSkill 10, defenseSkill 5, STR 11)
    int heroHP, heroHT, heroLvl, heroExp, heroAtk, heroDef, heroStr;
    float heroBusyT;             // attack animation still playing
    int attackTarget;            // mob id the hero goes to hit (-1 none)
    bool autoFight;              // "fight" button: hit the nearest enemy until none
    bool dead;
    float deathT;
    int killerType, deathDepth, kills, turns;

    // monsters, one list per floor
    QVector< QVector<Mob> > mobsByDepth;
    Sheet mobSheets[MOB_TYPES];
    float gameTime, regenAcc, respawnAcc;
    int nextMobId;
    bool fovDirty;               // a monster opened or closed a door
    QList<FloatText> floats;

    // items
    QVector< QList<Heap> > heapsByDepth;
    Sheet itemSheet;
    QList<Item> bag;                     // backpack, up to BAG_SIZE
    enum { BAG_SIZE = 20 };
    int gold;
    Item weapon, armor;                  // equipped
    int potionImage[12];                 // potion colours are shuffled every game
    bool invOpen;
    int invSel;                          // selected slot, -100 = none
    QRect bagRect, invCloseRect, invPanel;
    QRect invBtn[4];
    int invBtnAct[4];
    int pickupCell;                      // pick up when arriving here (-1 none)
    int scrollImage[12];                 // scroll runes are shuffled every game
    int invMode;                         // 0 normal, else the scroll kind waiting for a target
    int throwKind;                       // potion being aimed (-1 none)
    int throwSlot;

    // hero buffs (turns left)
    int levitateT, mindT, invisT, heroParalyzeT;
    int poisonT, rootT, slowT, confuseT;
    int sunPos, sunHeal;                 // sungrass: heal while standing on sunPos
    int earthPos, earthArmor;            // earthroot: armor while standing on earthPos
    float hunger, starveAcc, turnAcc;    // Hunger.level (hungry 260, starving 360)
    int shopDepth;                       // floor with the bazaar
    bool vialPlaced;
    QVector< QList<PlantSpot> > plantsByDepth;
    Sheet plantSheet, keeperSheet;
    float keeperT;
    // gas and fire on the floor
    // gas and fire are Blobs like in the original: a number per cell that spreads out
    enum { CLOUD_TOXIC = 0, CLOUD_PARALYTIC, CLOUD_FLAME, CLOUD_CONFUSION, BLOB_COUNT };
    int blob[BLOB_COUNT][Level::LENGTH];
    int blobVol[BLOB_COUNT];
    int burnT;                   // hero: turns left on fire
    struct Splash { int cell; QColor c; int ms; };
    QList<Splash> splashes;
    struct Flight { int from, to, kind, ms; };
    QList<Flight> flights;
    bool pendThrow; int pendLand, pendKind; float pendT;
    QList<Leaf> leaves;
    QRect fightRect;

    bool exploring;              // auto-explore is walking the hero
    bool exploreSkip[Level::LENGTH];   // reached but could not uncover more
    QRect exploreRect, stairsRect;     // on-screen buttons

    float waterT;
    float camX, camY;            // world pixel at the top-left of the screen
    bool manualCam;

    QPoint pressPos, lastPos;
    bool pressed, dragging;

    float transT;                // black fade after changing floor
    float searchT;               // search animation time left
    QString message;
    float messageT;

    QRect quitRect;
    QRect soundRect;
    QElapsedTimer clock;
    int lastMs;
    int frames, fps, fpsMs;
    QRect modeRect;

    // test modes for speed (tap the top bar): 0 normal, 1 hard-edged fog,
    // 2 hard fog + still water baked into the floor picture
    int perfMode;
    int hudView;                 // 0 clean top bar, 1-3 speed numbers + mode

    // text drawn once into pixmaps, redrawn only when it changes
    enum { TEXT_SLOTS = 32 };
    QString textStr[TEXT_SLOTS];
    QPixmap textPix[TEXT_SLOTS];
    QHash<QString, QPixmap> textCache;   // by string+style: Thai shaping is slow on the N8
    int warmStep;

    // time measurement (ms summed over one second)
    int tWater, tFloor, tFog, tHud, tLogic;
    int sWater, sFloor, sFog, sHud, sLogic;   // shown values (per frame)
    int stepCount, sSteps;
};

#endif
