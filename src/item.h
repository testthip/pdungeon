// item.h - items, heaps on the floor (Pixel Dungeon items/*, Heap.java)
#ifndef ITEM_H
#define ITEM_H

#include <QtCore/QString>
#include <QtCore/QList>

// Item kinds in groups: food, 12 potions, 12 scrolls, 11 melee weapons, 5 armors
enum ItemKind {
    IK_GOLD = 0,
    IK_RATION,
    IK_MEAT,                       // mystery meat (crab loot)
    IK_OVERPRICED,                 // shop ration
    IK_PASTY,
    IK_DEWDROP,
    IK_DEW_VIAL,                   // level = dew inside (0..100)

    IK_SEED_FIRST,
    IK_SEED_FIREBLOOM = IK_SEED_FIRST,
    IK_SEED_ICECAP,
    IK_SEED_SORROWMOSS,
    IK_SEED_DREAMWEED,
    IK_SEED_SUNGRASS,
    IK_SEED_EARTHROOT,
    IK_SEED_FADELEAF,

    IK_POT_FIRST,
    IK_POTION_HEALING = IK_POT_FIRST,
    IK_POTION_EXPERIENCE,
    IK_POTION_TOXIC,
    IK_POTION_PARALYTIC,
    IK_POTION_FLAME,
    IK_POTION_LEVITATION,
    IK_POTION_STRENGTH,
    IK_POTION_MINDVISION,
    IK_POTION_PURITY,
    IK_POTION_INVISIBILITY,
    IK_POTION_MIGHT,
    IK_POTION_FROST,

    IK_SCR_FIRST,
    IK_SCROLL_IDENTIFY = IK_SCR_FIRST,
    IK_SCROLL_TELEPORT,
    IK_SCROLL_REMOVECURSE,
    IK_SCROLL_RECHARGING,
    IK_SCROLL_MAPPING,
    IK_SCROLL_CHALLENGE,
    IK_SCROLL_TERROR,
    IK_SCROLL_LULLABY,
    IK_SCROLL_PSIONIC,
    IK_SCROLL_MIRROR,
    IK_SCROLL_UPGRADE,
    IK_SCROLL_ENCHANT,

    IK_WPN_FIRST,
    IK_DAGGER = IK_WPN_FIRST,
    IK_KNUCKLES,
    IK_SHORT_SWORD,
    IK_QUARTERSTAFF,
    IK_SPEAR,
    IK_MACE,
    IK_SWORD,
    IK_LONGSWORD,
    IK_BATTLE_AXE,
    IK_WAR_HAMMER,
    IK_GLAIVE,

    IK_ARM_FIRST,
    IK_CLOTH_ARMOR = IK_ARM_FIRST,
    IK_LEATHER_ARMOR,
    IK_MAIL_ARMOR,
    IK_SCALE_ARMOR,
    IK_PLATE_ARMOR,
    IK_ARM_END,

    // keys of the boss floors: never in the bag, counted in GameView::keySkel / keyIron
    IK_SKELETON_KEY = IK_ARM_END,
    IK_IRON_KEY,

    // thrown weapons (M6a)
    IK_MSL_FIRST,
    IK_DART = IK_MSL_FIRST,
    IK_SHURIKEN,
    IK_JAVELIN,
    IK_TOMAHAWK,
    IK_INCENDIARY_DART,
    IK_MSL_END,

    IK_KINDS
};

inline bool isPotion(int k) { return k >= IK_POT_FIRST && k < IK_SCR_FIRST; }
inline bool isScroll(int k) { return k >= IK_SCR_FIRST && k < IK_WPN_FIRST; }
inline bool isWeapon(int k) { return k >= IK_WPN_FIRST && k < IK_ARM_FIRST; }
inline bool isArmor(int k)  { return k >= IK_ARM_FIRST && k < IK_ARM_END; }
inline bool isMissile(int k) { return k >= IK_MSL_FIRST && k < IK_MSL_END; }
inline bool isKey(int k)    { return k == IK_SKELETON_KEY || k == IK_IRON_KEY; }
inline bool isFood(int k)   { return k == IK_RATION || k == IK_MEAT || k == IK_OVERPRICED || k == IK_PASTY; }
inline bool isSeed(int k)   { return k >= IK_SEED_FIRST && k < IK_POT_FIRST; }
enum { DEW_VIAL_MAX = 100 };

struct ItemInfo
{
    const char* name;     // Thai, UTF-8
    const char* desc;
    int image;            // index in items.png; potions/scrolls get shuffled looks
    int tier;             // weapons/armors 1..5
    float acu, dly;       // weapons: accuracy and delay (MeleeWeapon)
};

const ItemInfo& itemInfo(int kind);

// thrown weapons: damage range, strength needed, break chance when they hit (percent)
struct MissileInfo { int mn, mx, str, breakPct; float delay; };
const MissileInfo& missileInfo(int kind);

struct Item
{
    int kind;
    int quantity;
    int level;            // +1, -2 ... (weapons/armors)
    bool cursed;
    bool known;           // level and curse are known

    Item() : kind(IK_GOLD), quantity(1), level(0), cursed(false), known(true) {}
    Item(int k, int q = 1) : kind(k), quantity(q), level(0), cursed(false), known(true) {}

    bool stackable() const { return !isWeapon(kind) && !isArmor(kind) && kind != IK_DEW_VIAL; }
    bool stacksWith(const Item& o) const { return kind == o.kind && stackable(); }

    // weapons (MeleeWeapon): min = tier + lvl, max = (t*t - t + 10)/ACU*DLY + lvl*tier
    int minDamage() const;
    int maxDamage() const;
    // armor: DR = tier * (2 + lvl)
    int armorDR() const;
    // strength needed: weapons 8 + 2*tier, armor 7 + 2*tier, one less per +1
    int strReq() const;
};

// a pile of items lying on one cell (Heap.java)
struct Heap
{
    int pos;
    QList<Item> items;
    bool seen;            // the hero has seen it (drawn under the fog after that)
    int price;            // > 0: for sale in the shop
    int bones;            // > 0: the remains of an earlier hero (race * 1000 + level)

    Heap() : pos(-1), seen(false), price(0), bones(0) {}
};

// Generator.random for floors and Gold.random amount
Item randomFloorItem(int depth);
Item randomWeapon();
Item randomArmor();
Item randomMissile(int depth);
int randomGold(int depth);
Item randomSeed();
Item randomPotion(bool noStrength = true);
Item randomScroll();
// Item.price: what the shop pays; it sells for 5x that
int itemPrice(const Item& it);

#endif
