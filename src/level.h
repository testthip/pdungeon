// level.h - one dungeon floor (32 x 32), like Level.java
#ifndef LEVEL_H
#define LEVEL_H

#include <QtCore/QString>

class Level
{
public:
    enum { WIDTH = 32, HEIGHT = 32, LENGTH = WIDTH * HEIGHT };
    enum Feeling { NONE = 0, CHASM, WATER, GRASS };

    Level();

    // make a new random floor for this depth (RegularLevel + SewerLevel rules)
    void create(int depth);

    // change one cell and its flags
    void set(int cell, int terrain);
    void buildFlagMaps();

    int  tunnelTile() const;
    int  region() const { return (depth - 1) / 5; }   // 0 sewers .. 4 halls
    static bool inside(int x, int y) { return x >= 0 && y >= 0 && x < WIDTH && y < HEIGHT; }

    int  map[LENGTH];
    bool passable[LENGTH];
    bool losBlocking[LENGTH];
    bool avoid[LENGTH];
    bool water[LENGTH];
    bool pit[LENGTH];
    bool secret[LENGTH];

    bool visited[LENGTH];
    bool mapped[LENGTH];

    int  depth;
    int  feeling;
    int  entrance;
    int  exit;
    int  vault;      // hand-made vault on this floor (-1 = none)
    int  vaultLeft, vaultTop, vaultRight, vaultBottom;   // its room, walls included

    // the bazaar (a shop room) on this floor
    bool wantShop;   // set before create()
    int  shopKeeper; // cell of the shopkeeper, -1 = no shop
    int  shopLeft, shopTop, shopRight, shopBottom;

    // test build: every floor tries to get a vault, and it is shown on the map
    static bool testVaults;
    static QString vaultName(int v);   // Thai name for messages
    bool exitReachable() const;

    // ---- boss floors (5/10/15/20/25), laid out like Pixel Dungeon's *BossLevel
    // 1 sewer, 2 prison, 3 caves, 4 city, 5 halls; 0 for every other floor
    int  bossKind() const { return (depth % 5 == 0 && depth >= 5 && depth <= 25) ? depth / 5 : 0; }
    bool bossLayout;     // built by the boss builder (old saves have plain floors)
    int  bossState;      // bit 1 arena entered, 2 key dropped, 4 stairs up sealed
    int  arenaDoor;      // door of the arena / hall, -1 = none
    int  bossL, bossT, bossR, bossB;   // boss room (sewer/prison), walls included
    int  homeL, homeT, homeR, homeB;   // the little start room (caves/halls), walls included
    int  npc, npcKind;   // NPC standing on the floor (cell, kind 1 ghost 2 wandmaker 3 blacksmith), -1 = none
    int  altar;          // god altar cell (a statue you pray at), -1 = none
    int  ironKeyCell;    // prison: where the iron key lies, -1 = none
    enum { ST_ENTERED = 1, ST_KEY = 2, ST_SEALED = 4 };
};

#endif
