// terrain.cpp
#include "terrain.h"

namespace Terrain {

int flags[256];

void init()
{
    for (int i = 0; i < 256; i++)
        flags[i] = 0;

    flags[CHASM]        = AVOID | PIT | UNSTITCHABLE;
    flags[EMPTY]        = PASSABLE;
    flags[GRASS]        = PASSABLE | FLAMABLE;
    flags[EMPTY_WELL]   = PASSABLE;
    flags[WATER]        = PASSABLE | LIQUID | UNSTITCHABLE;
    flags[WALL]         = LOS_BLOCKING | SOLID | UNSTITCHABLE;
    flags[DOOR]         = PASSABLE | LOS_BLOCKING | FLAMABLE | SOLID | UNSTITCHABLE;
    flags[OPEN_DOOR]    = PASSABLE | FLAMABLE | UNSTITCHABLE;
    flags[ENTRANCE]     = PASSABLE;
    flags[EXIT]         = PASSABLE;
    flags[EMBERS]       = PASSABLE;
    flags[LOCKED_DOOR]  = LOS_BLOCKING | SOLID | UNSTITCHABLE;
    flags[PEDESTAL]     = PASSABLE | UNSTITCHABLE;
    flags[WALL_DECO]    = flags[WALL];
    flags[BARRICADE]    = FLAMABLE | SOLID | LOS_BLOCKING;
    flags[EMPTY_SP]     = flags[EMPTY] | UNSTITCHABLE;
    flags[HIGH_GRASS]   = PASSABLE | LOS_BLOCKING | FLAMABLE;
    flags[EMPTY_DECO]   = flags[EMPTY];
    flags[LOCKED_EXIT]  = SOLID;
    flags[UNLOCKED_EXIT]= PASSABLE;
    flags[SIGN]         = PASSABLE | FLAMABLE;
    flags[WELL]         = AVOID;
    flags[STATUE]       = SOLID;
    flags[STATUE_SP]    = flags[STATUE] | UNSTITCHABLE;
    flags[BOOKSHELF]    = flags[BARRICADE] | UNSTITCHABLE;
    flags[ALCHEMY]      = PASSABLE;

    flags[CHASM_WALL]     = flags[CHASM];
    flags[CHASM_FLOOR]    = flags[CHASM];
    flags[CHASM_FLOOR_SP] = flags[CHASM];
    flags[CHASM_WATER]    = flags[CHASM];

    flags[SECRET_DOOR]           = flags[WALL] | SECRET | UNSTITCHABLE;
    flags[TOXIC_TRAP]            = AVOID;
    flags[SECRET_TOXIC_TRAP]     = flags[EMPTY] | SECRET;
    flags[FIRE_TRAP]             = AVOID;
    flags[SECRET_FIRE_TRAP]      = flags[EMPTY] | SECRET;
    flags[PARALYTIC_TRAP]        = AVOID;
    flags[SECRET_PARALYTIC_TRAP] = flags[EMPTY] | SECRET;
    flags[POISON_TRAP]           = AVOID;
    flags[SECRET_POISON_TRAP]    = flags[EMPTY] | SECRET;
    flags[ALARM_TRAP]            = AVOID;
    flags[SECRET_ALARM_TRAP]     = flags[EMPTY] | SECRET;
    flags[LIGHTNING_TRAP]        = AVOID;
    flags[SECRET_LIGHTNING_TRAP] = flags[EMPTY] | SECRET;
    flags[GRIPPING_TRAP]         = AVOID;
    flags[SECRET_GRIPPING_TRAP]  = flags[EMPTY] | SECRET;
    flags[SUMMONING_TRAP]        = AVOID;
    flags[SECRET_SUMMONING_TRAP] = flags[EMPTY] | SECRET;
    flags[INACTIVE_TRAP]         = flags[EMPTY];

    for (int i = WATER_TILES; i < WATER_TILES + 16; i++)
        flags[i] = flags[WATER];
}

int discover(int terr)
{
    switch (terr) {
    case SECRET_DOOR:           return DOOR;
    case SECRET_FIRE_TRAP:      return FIRE_TRAP;
    case SECRET_PARALYTIC_TRAP: return PARALYTIC_TRAP;
    case SECRET_TOXIC_TRAP:     return TOXIC_TRAP;
    case SECRET_POISON_TRAP:    return POISON_TRAP;
    case SECRET_ALARM_TRAP:     return ALARM_TRAP;
    case SECRET_LIGHTNING_TRAP: return LIGHTNING_TRAP;
    case SECRET_GRIPPING_TRAP:  return GRIPPING_TRAP;
    case SECRET_SUMMONING_TRAP: return SUMMONING_TRAP;
    default:                    return terr;
    }
}

} // namespace Terrain
