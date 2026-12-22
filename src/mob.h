// mob.h - monsters: stats from the original Rat/Gnoll/Crab.java, AI state
#ifndef MOB_H
#define MOB_H

#include "sheet.h"
#include "level.h"
#include "item.h"

enum MobType {
    MOB_RAT = 0, MOB_GNOLL, MOB_CRAB,
    // M5a: the rest of the original bestiary
    MOB_SKELETON, MOB_THIEF, MOB_SWARM, MOB_SHAMAN, MOB_BAT, MOB_BRUTE, MOB_SPINNER,
    MOB_ELEMENTAL, MOB_MONK, MOB_WARLOCK, MOB_GOLEM, MOB_SUCCUBUS, MOB_EYE, MOB_SCORPIO,
    // M5b: bosses and their helpers
    MOB_GOO, MOB_TENGU, MOB_DM300, MOB_KING, MOB_UNDEAD, MOB_YOG, MOB_FIST_BURN, MOB_FIST_ROT, MOB_LARVA,
    // M7: from Shattered Pixel Dungeon
    MOB_SNAKE, MOB_SLIME, MOB_WRAITH, MOB_ALBINO, MOB_HERMIT, MOB_CAUSTIC,
    MOB_GNOLL_GUARD, MOB_GHOUL, MOB_NECRO, MOB_RIPPER, MOB_NECRO_SKEL,
    MOB_TYPES
};
enum MobFlags { MF_BOSS = 1, MF_IMMOBILE = 2, MF_ACT = 4 };   // MF_ACT: has its own bossAct()
// ranged attacks (Shaman lightning, Warlock shadow bolt, Eye beam, Scorpio spit)
enum MobRanged { RNG_NONE = 0, RNG_LIGHTNING, RNG_BOLT, RNG_BEAM, RNG_SPIT, RNG_DART };
enum MobState { MS_SLEEPING = 0, MS_WANDERING, MS_HUNTING };

struct MobInfo
{
    const char* name;      // Thai, UTF-8
    const char* sheet;     // resource path
    int fw, fh;            // frame size in the png
    int HT, defense, attack, dmgMin, dmgMax, dr, exp, maxLvl;
    float speed;
    bool flying;           // over chasms and water; no trampling
    int ranged, rMin, rMax;
    const Anim* idle;
    const Anim* run;
    const Anim* attackAnim;
    const Anim* die;
    int flags;
};

const MobInfo& mobInfo(int type);

// Bestiary.mobClass for floors 1-26 (boss floors use the floor above until M5b)
int randomMobType(int depth);

struct Mob
{
    int id;
    int type;
    int pos, fromPos;        // cell, and the cell it is sliding from
    float moveT;             // 0..1 slide progress (1 = standing)
    bool flip;
    int HP, HT;
    int burnT;               // turns left on fire (Burning)
    int soulT;               // Warlock's soul mark (turns left)
    int state;
    int target;              // cell it walks to (-1 none)
    float time;              // game time of its next turn
    bool alive;
    bool alerted;            // hit or heard: acts as "justAlerted" next turn
    bool enemySeen;          // knows where the hero is (else is caught off guard)
    bool seen;               // was visible to the hero last check
    float dieT;              // fade-out after death
    float alertT;            // "!" over the head
    int paralyzeT;           // turns it cannot act (paralytic gas, frost)
    int terrorT;             // turns it runs away (scroll of terror)
    int poisonT;             // sorrowmoss
    int confuseT;            // dreamweed gas: walks at random
    int bossT, bossF;        // boss counters (summon timer, pumped up, ...)
    int down;                // Ghoul: 1 while crumpled (revives when reviveT passes)
    float reviveT;
    Item loot;               // a thief's stolen item (kind < 0: none)
    AnimPlayer anim;

    Mob() : id(0), type(0), pos(0), fromPos(0), moveT(1.0f), flip(false), HP(1), HT(1),
            state(MS_SLEEPING), target(-1), time(0.0f), alive(true), alerted(false),
            enemySeen(false), seen(false), dieT(0.0f), alertT(0.0f), burnT(0), soulT(0), paralyzeT(0), terrorT(0), poisonT(0), confuseT(0), bossT(0), bossF(0), down(0), reviveT(0.0f) { loot.kind = -1; }
};

#endif
