// garden.cpp - M3c: hunger, food, plants and seeds, dew, pedestal prizes, the shop.
// Rules follow Pixel Dungeon (watabou, GPLv3): Hunger.java, food/*, plants/*,
// Dewdrop.java, DewVial.java, HighGrass.java, ShopPainter.java.
#include "gameview.h"
#include "terrain.h"
#include "rng.h"

#include <QPainter>
#include <qmath.h>

enum { KILL_HUNGER = -6, KILL_POISON = -7 };

static const float HUNGRY = 260.0f;
static const float STARVING = 360.0f;

// ------------------------------------------------------------------ hunger

// Hunger.act: +1 per turn; at 260 "hungry", at 360 starving: no regeneration
// and 30% chance every 10 turns to lose 1 HP
void GameView::hungerTurn(float time)
{
    if (hunger < STARVING) {
        float nl = hunger + time;
        if (nl >= STARVING) {
            nl = STARVING;
            showMessage(QString::fromUtf8("อดอยาก! หาอะไรกินด่วน"));
            interruptHero();
        } else if (nl >= HUNGRY && hunger < HUNGRY) {
            showMessage(QString::fromUtf8("เริ่มหิวแล้ว"));
        }
        hunger = nl;
        return;
    }
    starveAcc += time;
    while (starveAcc >= 10.0f && !dead) {
        starveAcc -= 10.0f;
        if (Random::Float() < 0.3f) {
            showMessage(QString::fromUtf8("อดอยาก! หาอะไรกินด่วน"));
            damageHero(1, KILL_HUNGER);
        }
    }
}

void GameView::eatFood(int kind)
{
    playSound(SND_EAT);
    float energy = HUNGRY;                         // Food (ration)
    if (kind == IK_PASTY) energy = STARVING;
    else if (kind != IK_RATION) energy = STARVING - HUNGRY;   // meat, overpriced
    hunger -= energy;
    if (hunger < 0) hunger = 0;
    starveAcc = 0;

    QString extra;
    if (heroClass == 0 && heroHP < heroHT) {          // warriors: any food heals a little
        int heal = qMin(5, heroHT - heroHP);
        heroHP += heal;
        addFloat(hero.cell(), QString("+%1").arg(heal), QColor(120, 255, 120));
    }
    if (heroClass == 1 && wandCharges < 3) {           // mages: food recharges the wand
        wandCharges++;
        extra = QString::fromUtf8(" · ไม้เวทได้ประจุ");
    }
    if (kind != IK_MEAT) {
        showMessage(QString::fromUtf8("กิน%1 · อิ่มแล้ว").arg(QString::fromUtf8(itemInfo(kind).name)) + extra);
        return;
    }
    // MysteryMeat: one time in five each of these
    switch (Random::Int(5)) {
    case 0:
        showMessage(QString::fromUtf8("ร้อน! เนื้อลุกเป็นไฟ"));
        igniteHero();
        break;
    case 1:
        showMessage(QString::fromUtf8("ขาชา ขยับไม่ได้!"));
        rootT = qMax(rootT, 10);
        break;
    case 2:
        showMessage(QString::fromUtf8("รู้สึกไม่สบาย · ติดพิษ"));
        poisonT = qMax(poisonT, heroHT / 5);
        break;
    case 3:
        showMessage(QString::fromUtf8("อิ่มจนอืด · ตัวช้าลง"));
        slowT = qMax(slowT, 10);
        break;
    default:
        showMessage(QString::fromUtf8("กินเนื้อลึกลับ · รสชาติแปลก ๆ"));
        break;
    }
}

// once per whole turn: poison, roots, slow, confusion, sungrass, earthroot
void GameView::statusTurn()
{
    if (poisonT > 0) {
        int dmg = poisonT / 3 + 1;         // Poison: hurts less as it wears off
        poisonT--;
        damageHero(dmg, KILL_POISON);
        if (dead) return;
    }
    if (rootT > 0) rootT--;
    if (slowT > 0) slowT--;
    if (confuseT > 0) confuseT--;

    if (sunPos >= 0) {
        if (hero.cell() != sunPos) {
            sunPos = -1;
        } else if (heroHP < heroHT) {
            int h = qMin(sunHeal, heroHT - heroHP);
            heroHP += h;
            addFloat(hero.cell(), QString("+%1").arg(h), QColor(120, 255, 120));
            sunHeal++;                      // Sungrass.Health: heals faster and faster
        }
    }
    if (earthPos >= 0 && hero.cell() != earthPos) {
        earthPos = -1;
        earthArmor = 0;
    }
}

void GameView::mobPoisonTick(Mob& m)
{
    if (m.poisonT > 0) {
        int dmg = m.poisonT / 3 + 1;
        m.poisonT--;
        damageMob(m, dmg);
    }
}

// ------------------------------------------------------------------ plants

int GameView::plantAt(int cell) const
{
    const QList<PlantSpot>& ps = plantsByDepth[depth];
    for (int i = 0; i < ps.size(); i++)
        if (ps[i].pos == cell)
            return i;
    return -1;
}

// Seed.onThrow / AC_PLANT: grows where it lands, if it can
void GameView::plantSeed(int cell, int kind)
{
    if (!level->passable[cell] || level->pit[cell] || level->water[cell]
        || heapAt(cell) || cell == level->entrance || cell == level->exit || inShop(cell)) {
        dropItem(cell, Item(kind));       // just lies there as an item
        return;
    }
    int old = plantAt(cell);
    if (old >= 0)
        plants().removeAt(old);
    PlantSpot sp;
    sp.pos = cell;
    sp.type = kind - IK_SEED_FIRST;
    plants().append(sp);
    if (level->map[cell] == Terrain::HIGH_GRASS || level->map[cell] == Terrain::EMBERS) {
        setCell(cell, Terrain::GRASS);
        fovDirty = true;
    }
    if (fov[cell])
        showMessage(QString::fromUtf8("ปลูก%1แล้ว").arg(QString::fromUtf8(itemInfo(kind).name).mid(5)));
}

// Plant.activate: whoever steps on it sets it off (a floating hero does not)
void GameView::pressPlant(int cell, Mob* m)
{
    int idx = plantAt(cell);
    if (idx < 0)
        return;
    bool isHero = (m == 0);
    if (isHero && levitateT > 0)
        return;
    int type = plants()[idx].type;
    plants().removeAt(idx);
    bool vis = fov[cell];
    QString who = isHero ? QString::fromUtf8("คุณ") : QString::fromUtf8(mobInfo(m->type).name);

    switch (type) {
    case 0:                                // Firebloom
        if (vis) showMessage(QString::fromUtf8("ดอกเพลิงระเบิดเป็นไฟ!"));
        seedBlob(CLOUD_FLAME, cell, 2);
        break;
    case 1:                                // Icecap
        if (vis) showMessage(QString::fromUtf8("หมวกน้ำแข็งปล่อยความเย็นจัด"));
        shatter(cell, IK_POTION_FROST);
        break;
    case 2: {                              // Sorrowmoss
        int t = 4 + depth / 2;
        if (isHero) poisonT = qMax(poisonT, t);
        else m->poisonT = qMax(m->poisonT, t);
        if (vis) showMessage(QString::fromUtf8("%1ติดพิษจากมอสเศร้า").arg(who));
        break;
    }
    case 3:                                // Dreamweed
        if (vis) showMessage(QString::fromUtf8("หญ้าฝันปล่อยแก๊สมึนงง"));
        seedBlob(CLOUD_CONFUSION, cell, 100);
        break;
    case 4:                                // Sungrass
        if (isHero) {
            sunPos = cell;
            sunHeal = 1;
            showMessage(QString::fromUtf8("แสงตะวันอุ่น ๆ · ยืนนิ่งไว้จะฟื้นเลือด"));
        }
        break;
    case 5:                                // Earthroot
        if (isHero) {
            earthPos = cell;
            earthArmor = heroHT;
            showMessage(QString::fromUtf8("รากไม้หุ้มตัว · กันดาเมจ %1 ตราบที่ยืนอยู่ที่นี่").arg(earthArmor));
        }
        break;
    case 6:                                // Fadeleaf
        if (isHero) {
            teleportHero();
        } else {
            int c = randomRespawnCell();
            if (c >= 0) {
                m->pos = m->fromPos = c;
                m->moveT = 1.0f;
                m->state = MS_WANDERING;
                m->target = randomDestination();
                if (vis) showMessage(QString::fromUtf8("%1หายวับไป").arg(who));
            }
        }
        break;
    }
}

void GameView::drawPlants(QPainter& p, int cx0, int cy0)
{
    const QList<PlantSpot>& ps = plants();
    for (int i = 0; i < ps.size(); i++) {
        int c = ps[i].pos;
        if (!knownCell(c))
            continue;
        plantSheet.draw(p, (c % Level::WIDTH) * TILE - cx0, (c / Level::WIDTH) * TILE - cy0, ps[i].type);
    }
}

// HighGrass.trample: 1 in 18 a seed, 1 in 6 a dewdrop
void GameView::grassDrop(int cell)
{
    if (Random::Int(18) == 0)
        dropItem(cell, randomSeed());
    if (Random::Int(6) == 0)
        dropItem(cell, Item(IK_DEWDROP));
    Heap* h = heapAt(cell);
    if (h && fov[cell])
        h->seen = true;
}

// ------------------------------------------------------------------ dew

// Dewdrop.doPickUp: heals at once, or goes into a vial when HP is full
bool GameView::takeDew(Item& dew)
{
    playSound(SND_DEW);
    Item* vial = 0;
    for (int i = 0; i < bag.size(); i++)
        if (bag[i].kind == IK_DEW_VIAL) vial = &bag[i];
    if (heroHP < heroHT || !vial || vial->level >= DEW_VIAL_MAX) {
        int value = 1 + (depth - 1) / 5;
        if (heroClass == 3)
            value = (value * 3 + 1) / 2;       // huntresses gain more from dew
        int effect = qMin(heroHT - heroHP, value * dew.quantity);
        if (effect > 0) {
            heroHP += effect;
            addFloat(hero.cell(), QString("+%1").arg(effect), QColor(120, 255, 120));
        }
    } else {
        vial->level = qMin((int)DEW_VIAL_MAX, vial->level + dew.quantity);
        if (vial->level >= DEW_VIAL_MAX)
            showMessage(QString::fromUtf8("ขวดน้ำค้างเต็มแล้ว!"));
    }
    return true;
}

// DewVial.drink: a little dew already heals a lot
void GameView::drinkDew()
{
    for (int i = 0; i < bag.size(); i++) {
        if (bag[i].kind != IK_DEW_VIAL)
            continue;
        int v = bag[i].level;
        if (v <= 0) {
            showMessage(QString::fromUtf8("ขวดว่างเปล่า"));
            return;
        }
        int value = (int)ceil(pow((double)v, log10(20.0)) / 20.0 * heroHT);
        int effect = qMin(heroHT - heroHP, value);
        heroHP += effect;
        bag[i].level = 0;
        invOpen = false;
        addFloat(hero.cell(), QString("+%1").arg(effect), QColor(120, 255, 120));
        showMessage(QString::fromUtf8("ดื่มน้ำค้างจากขวด"));
        heroSpend(1.0f);
        return;
    }
}

// DewVial: a full vial brings you back once
bool GameView::tryRevive()
{
    for (int i = 0; i < bag.size(); i++) {
        if (bag[i].kind == IK_DEW_VIAL && bag[i].level >= DEW_VIAL_MAX) {
            bag[i].level = 0;
            heroHP = heroHT;
            poisonT = 0;
            hunger = qMin(hunger, HUNGRY - 1);
            addFloat(hero.cell(), QString::fromUtf8("ฟื้น!"), QColor(120, 255, 120));
            showMessage(QString::fromUtf8("ขวดน้ำค้างช่วยชีวิตคุณไว้!"));
            return true;
        }
    }
    return false;
}

// ------------------------------------------------------------------ pedestals

// a prize on every pedestal of a vault or a study (Room.Type.VAULT/STUDY prizes)
void GameView::placePrizes()
{
    for (int c = 0; c < Level::LENGTH; c++) {
        if (level->map[c] != Terrain::PEDESTAL || heapAt(c))
            continue;
        Item it;
        int r = Random::Int(10);
        if (r < 4) {
            it = Random::Int(2) ? randomWeapon() : randomArmor();
            it.level = 1 + (Random::Int(3) == 0 ? 1 : 0);   // a good one, never cursed
            it.cursed = false;
            it.known = true;
        } else if (r < 7) {
            it = randomPotion();
            if (it.kind == IK_POTION_HEALING || Random::Int(2)) it.quantity = 2;
        } else {
            it = randomScroll();
        }
        dropItem(c, it);
    }
}

// ------------------------------------------------------------------ the shop

bool GameView::inShop(int cell) const
{
    if (level->shopKeeper < 0)
        return false;
    int x = cell % Level::WIDTH, y = cell / Level::WIDTH;
    return x > level->shopLeft && x < level->shopRight && y > level->shopTop && y < level->shopBottom;
}

// ShopPainter: goods along the walls, the keeper in the middle
void GameView::setupShop()
{
    if (level->shopKeeper < 0)
        return;
    level->passable[level->shopKeeper] = false;   // nobody walks through him

    QList<Item> goods;
    Item w(Random::Int(2) ? (Random::Int(2) ? IK_QUARTERSTAFF : IK_SPEAR)
                          : (Random::Int(2) ? IK_SWORD : IK_MACE));
    goods << w;
    goods << Item(Random::Int(2) ? IK_LEATHER_ARMOR : IK_MAIL_ARMOR);
    goods << Item(IK_POTION_HEALING) << randomPotion();
    goods << Item(IK_SCROLL_IDENTIFY) << Item(IK_SCROLL_REMOVECURSE) << Item(IK_SCROLL_MAPPING) << randomScroll();
    goods << Item(IK_OVERPRICED) << Item(IK_OVERPRICED) << randomSeed();

    // cells along the inside of the walls, not in front of a door
    QList<int> spots;
    for (int y = level->shopTop + 1; y < level->shopBottom; y++)
        for (int x = level->shopLeft + 1; x < level->shopRight; x++) {
            bool edge = x == level->shopLeft + 1 || x == level->shopRight - 1
                     || y == level->shopTop + 1 || y == level->shopBottom - 1;
            int c = x + y * Level::WIDTH;
            if (!edge || c == level->shopKeeper)
                continue;
            bool nearDoor = false;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int t = level->map[c + dx + dy * Level::WIDTH];
                    if (t == Terrain::DOOR || t == Terrain::OPEN_DOOR || t == Terrain::SECRET_DOOR)
                        nearDoor = true;
                }
            if (!nearDoor)
                spots << c;
        }
    // spread the goods evenly round the room
    int n = qMin(goods.size(), spots.size());
    for (int i = 0; i < n; i++) {
        int c = spots[i * spots.size() / n];
        Item it = goods[i];
        it.known = true;
        dropItem(c, it);
        Heap* h = heapAt(c);
        h->price = shopPrice(it);
    }
}

// standing on goods and tapping yourself: buy them
void GameView::buyHere()
{
    Heap* h = heapAt(hero.cell());
    if (!h || h->price <= 0 || h->items.isEmpty())
        return;
    const Item& it = h->items[0];
    if (gold < h->price) {
        showMessage(QString::fromUtf8("ทองไม่พอ · %1 ราคา %2 ทอง (มี %3)")
                    .arg(itemName(it)).arg(h->price).arg(gold));
        return;
    }
    {
        bool room = bag.size() < BAG_SIZE;
        for (int i = 0; i < bag.size() && !room; i++)
            if (bag[i].stacksWith(it)) room = true;
        if (!room) {
            showMessage(QString::fromUtf8("กระเป๋าเต็ม"));
            return;
        }
    }
    gold -= h->price;
    showMessage(QString::fromUtf8("ซื้อ %1 · %2 ทอง").arg(itemName(it)).arg(h->price));
    h->price = 0;
    pickUp();
}

// WndTradeItem: the keeper pays Item.price for anything you sell him
void GameView::sellSelected()
{
    if (invSel < 0 || invSel >= bag.size())
        return;
    Item it = bag[invSel];
    int p = itemPrice(it);
    if (p <= 0)
        return;
    bag.removeAt(invSel);
    if (invSel >= bag.size())
        invSel = bag.size() - 1;
    gold += p;
    showMessage(QString::fromUtf8("ขาย %1 ได้ %2 ทอง").arg(itemName(it)).arg(p));
}
