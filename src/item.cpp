// item.cpp - item table (names in Thai, numbers and images from Pixel Dungeon)
#include "item.h"
#include "rng.h"

static const ItemInfo INFO[IK_KINDS] = {
    { "ทอง", "เหรียญทอง ใช้ซื้อของในร้านค้า", 14, 0, 1, 1 },
    { "เสบียง", "อาหารแห้งก้อนใหญ่ กินแล้วอิ่มนาน", 4, 0, 1, 1 },
    { "เนื้อลึกลับ", "เนื้อจากมอนสเตอร์ กินแล้วอิ่มนิดหน่อย แต่อาจมีผลแปลก ๆ", 113, 0, 1, 1 },
    { "เสบียงราคาแพง", "เสบียงก้อนเล็กจากร้านค้า อิ่มพอประมาณ", 115, 0, 1, 1 },
    { "พาย", "พายก้อนโต กินแล้วอิ่มเต็มที่", 112, 0, 1, 1 },
    { "หยดน้ำค้าง", "น้ำค้างใส ๆ ฟื้นเลือดเล็กน้อยเมื่อเก็บ ถ้ามีขวดน้ำค้างและเลือดเต็ม จะเก็บลงขวด", 81, 0, 1, 1 },
    { "ขวดน้ำค้าง", "เก็บน้ำค้างได้ 100 หยด ดื่มแล้วฟื้นเลือดตามปริมาณ ถ้าเต็มขวดตอนตาย จะชุบชีวิตคุณ 1 ครั้ง", 120, 0, 1, 1 },
    { "เมล็ดดอกเพลิง", "ปลูกแล้วถ้ามีใครเหยียบ จะลุกเป็นไฟ", 88, 0, 1, 1 },
    { "เมล็ดหมวกน้ำแข็ง", "ปลูกแล้วถ้ามีใครเหยียบ ทุกตัวรอบ ๆ จะถูกแช่แข็ง", 89, 0, 1, 1 },
    { "เมล็ดมอสเศร้า", "ปลูกแล้วถ้ามีใครเหยียบ จะติดพิษ", 90, 0, 1, 1 },
    { "เมล็ดหญ้าฝัน", "ปลูกแล้วถ้ามีใครเหยียบ จะปล่อยแก๊สมึนงง ทำให้เดินมั่ว", 91, 0, 1, 1 },
    { "เมล็ดหญ้าตะวัน", "ปลูกแล้วเหยียบเอง ยืนนิ่งอยู่จะฟื้นเลือดเรื่อย ๆ", 92, 0, 1, 1 },
    { "เมล็ดรากดิน", "ปลูกแล้วเหยียบเอง ได้เกราะรากไม้กันดาเมจ ตราบที่ยังยืนอยู่ที่เดิม", 93, 0, 1, 1 },
    { "เมล็ดใบจาง", "ปลูกแล้วถ้ามีใครเหยียบ จะวาร์ปไปที่อื่นในชั้น", 94, 0, 1, 1 },

    // potions (image -1: colour shuffled every game)
    { "ยาฟื้นพลัง", "ดื่มแล้วเลือดเต็มทันที", -1, 0, 1, 1 },
    { "ยาประสบการณ์", "ดื่มแล้วเลเวลอัปทันที 1 เลเวล", -1, 0, 1, 1 },
    { "ยาแก๊สพิษ", "ขวดแตกแล้วเกิดแก๊สพิษสีเขียว ทุกตัวที่อยู่ในแก๊สจะเสียเลือดทุกเทิร์น ควรปาใส่ศัตรู ถ้าดื่มขวดจะแตกใต้เท้าคุณเอง", -1, 0, 1, 1 },
    { "ยาแก๊สอัมพาต", "ขวดแตกแล้วเกิดแก๊สสีเหลือง ทุกตัวในแก๊สจะขยับไม่ได้ ควรปาใส่ศัตรู", -1, 0, 1, 1 },
    { "ยาเพลิงเหลว", "ขวดแตกแล้วลุกเป็นไฟ เผาทุกตัวที่ยืนอยู่ และเผาหญ้าเป็นเถ้า ควรปาใส่ศัตรู", -1, 0, 1, 1 },
    { "ยาลอยตัว", "ลอยได้ 20 เทิร์น ข้ามเหวและน้ำได้ เดินไม่มีเสียง", -1, 0, 1, 1 },
    { "ยาเพิ่มพลัง", "เพิ่มแรง (STR) ถาวร 1 แต้ม ทำให้ใช้อาวุธและเกราะหนักได้", -1, 0, 1, 1 },
    { "ยาจิตทิพย์", "มองเห็นมอนสเตอร์ทุกตัวในชั้นได้ 20 เทิร์น แม้อยู่หลังกำแพง", -1, 0, 1, 1 },
    { "ยาบริสุทธิ์", "ล้างแก๊สและไฟรอบตัวให้หมดไป", -1, 0, 1, 1 },
    { "ยาล่องหน", "มอนสเตอร์มองไม่เห็นคุณ 15 เทิร์น", -1, 0, 1, 1 },
    { "ยาพลังยักษ์", "เพิ่มแรง 1 แต้มและเลือดสูงสุด 5 ถาวร", -1, 0, 1, 1 },
    { "ยาเยือกแข็ง", "ขวดแตกแล้วเย็นจัด ทุกตัวรอบ ๆ ถูกแช่แข็งขยับไม่ได้ ควรปาใส่ศัตรู", -1, 0, 1, 1 },

    // scrolls (rune shuffled every game)
    { "ม้วนตรวจสอบ", "บอกระดับ +/- และคำสาปของอาวุธหรือเกราะ 1 ชิ้นที่เลือก", -2, 0, 1, 1 },
    { "ม้วนเทเลพอร์ต", "ย้ายคุณไปจุดสุ่มในชั้นนี้ทันที ใช้หนีตอนเลือดน้อย", -2, 0, 1, 1 },
    { "ม้วนล้างคำสาป", "ล้างคำสาปของอาวุธและเกราะทุกชิ้นที่มี ทำให้ถอดของต้องคำสาปได้", -2, 0, 1, 1 },
    { "ม้วนชาร์จพลัง", "ชาร์จไม้กายสิทธิ์ (ยังไม่มีในเกมนี้)", -2, 0, 1, 1 },
    { "ม้วนแผนที่", "เปิดแผนที่ทั้งชั้น รวมถึงประตูลับ", -2, 0, 1, 1 },
    { "ม้วนท้าทาย", "ส่งเสียงท้าทายดังก้อง มอนสเตอร์ทั้งชั้นตื่นและวิ่งมาหาคุณ", -2, 0, 1, 1 },
    { "ม้วนหวาดกลัว", "มอนสเตอร์ที่มองเห็นจะวิ่งหนี 10 เทิร์น", -2, 0, 1, 1 },
    { "ม้วนกล่อมนอน", "มอนสเตอร์ที่มองเห็นจะหลับ", -2, 0, 1, 1 },
    { "ม้วนระเบิดจิต", "ฆ่ามอนสเตอร์ทุกตัวที่มองเห็น แต่คุณเสียเลือด 1/3 ถึง 1/2", -2, 0, 1, 1 },
    { "ม้วนเงาแฝด", "สร้างร่างแยกช่วยสู้ (ยังไม่มีในเกมนี้)", -2, 0, 1, 1 },
    { "ม้วนอัปเกรด", "อาวุธหรือเกราะที่เลือก +1 และล้างคำสาป", -2, 0, 1, 1 },
    { "ม้วนเสริมพลัง", "ใส่พลังพิเศษให้อาวุธ (ยังไม่มีในเกมนี้)", -2, 0, 1, 1 },

    // weapons: tier, ACU, DLY (MeleeWeapon subclasses)
    { "มีดสั้น", "เบาและแม่นยำ", 19, 1, 1.2f, 1.0f },
    { "สนับมือ", "ตีเร็วมาก 2 ครั้งต่อเทิร์น แต่เบา", 16, 1, 1.0f, 0.5f },
    { "ดาบสั้น", "ดาบพื้นฐาน", 2, 1, 1.0f, 1.0f },
    { "กระบองยาว", "ไม้ยาวแข็งแรง", 17, 2, 1.0f, 1.0f },
    { "หอก", "แรงแต่ตีช้า", 29, 2, 1.0f, 1.5f },
    { "ตะบอง", "ตีเร็ว แต่ดาเมจน้อยกว่า", 18, 3, 1.0f, 0.8f },
    { "ดาบ", "ดาบมาตรฐานของนักรบ", 20, 3, 1.0f, 1.0f },
    { "ดาบยาว", "ดาบใหญ่ แรงมาก", 21, 4, 1.0f, 1.0f },
    { "ขวานศึก", "แม่นยำและแรง", 22, 4, 1.2f, 1.0f },
    { "ค้อนศึก", "หนักมาก แม่นยำ", 23, 5, 1.2f, 1.0f },
    { "ง้าว", "อาวุธด้ามยาวที่แรงที่สุด", 30, 5, 1.0f, 1.0f },

    // armors: tier
    { "เกราะผ้า", "บางเบา", 24, 1, 1, 1 },
    { "เกราะหนัง", "เบาและพอกันได้", 25, 2, 1, 1 },
    { "เกราะโซ่", "ห่วงเหล็กถักกันได้ดี", 26, 3, 1, 1 },
    { "เกราะเกล็ด", "แผ่นเหล็กเรียงเป็นเกล็ด หนัก", 27, 4, 1, 1 },
    { "เกราะเหล็ก", "หนักที่สุดและกันได้ดีที่สุด", 28, 5, 1, 1 },

    // keys
    { "กุญแจโครงกระดูก", "เปิดทางออกที่ถูกล็อกของชั้นบอส", 8, 0, 1, 1 },
    { "กุญแจเหล็ก", "เปิดประตูห้องประลองของชั้นนี้", 9, 0, 1, 1 },

    // thrown weapons
    { "ลูกดอก", "เหล็กแหลมถ่วงน้ำหนักไว้ปาให้พุ่งตรง ใช้ซ้ำได้", 31, 1, 1, 1 },
    { "ชูริเก็น", "ดาวเหล็กคมกริบ ปาได้เร็วเป็นสองเท่า", 15, 2, 1, 1 },
    { "หอกซัด", "หอกสั้นปาไกลแรงดี ต้องใช้แรงมาก", 110, 4, 1, 1 },
    { "ขวานซัด", "ขวานมือเดียวที่ปาแล้วแรงจัด ต้องใช้แรงมาก", 107, 5, 1, 1 },
    { "ลูกดอกเพลิง", "ลูกดอกชุบน้ำมัน ปาแล้วลุกเป็นไฟ ใช้ได้ครั้งเดียว", 108, 1, 1, 1 },
};

// min, max, strength, break %, delay
static const MissileInfo MSL[IK_MSL_END - IK_MSL_FIRST] = {
    { 1, 4, 10, 0, 1.0f },      // dart
    { 2, 6, 13, 20, 0.5f },     // shuriken
    { 2, 15, 15, 15, 1.0f },    // javelin
    { 4, 20, 17, 15, 1.0f },    // tomahawk
    { 1, 2, 12, 100, 1.0f },    // incendiary dart
};

const MissileInfo& missileInfo(int kind)
{
    if (kind < IK_MSL_FIRST || kind >= IK_MSL_END)
        kind = IK_MSL_FIRST;
    return MSL[kind - IK_MSL_FIRST];
}

const ItemInfo& itemInfo(int kind)
{
    if (kind < 0 || kind >= IK_KINDS)
        kind = 0;
    return INFO[kind];
}

int Item::minDamage() const
{
    return itemInfo(kind).tier + level;
}

int Item::maxDamage() const
{
    const ItemInfo& ii = itemInfo(kind);
    int t = ii.tier;
    return (int)((t * t - t + 10) / ii.acu * ii.dly) + level * t;
}

int Item::armorDR() const
{
    int dr = itemInfo(kind).tier * (2 + level);
    return dr < 0 ? 0 : dr;
}

int Item::strReq() const
{
    int t = itemInfo(kind).tier;
    return (isWeapon(kind) ? 8 + 2 * t : 7 + 2 * t) - level;
}

// Gold.random: Random.Int(30 + depth * 10, 60 + depth * 20)
int randomGold(int depth)
{
    return Random::Int(30 + depth * 10, 60 + depth * 20);
}

static int pick(const float* w, int n)
{
    float sum = 0;
    for (int i = 0; i < n; i++) sum += w[i];
    float v = Random::Float(sum);
    for (int i = 0; i < n; i++) {
        if (v < w[i]) return i;
        v -= w[i];
    }
    return 0;
}

// Weapon.random / Armor.random: 40% get +/-1..3, minus ones are cursed
static void randomLevel(Item& it)
{
    it.known = false;
    if (Random::Float() < 0.4f) {
        int n = 1;
        if (Random::Int(3) == 0) {
            n++;
            if (Random::Int(3) == 0)
                n++;
        }
        if (Random::Int(2) == 0) {
            it.level = n;
        } else {
            it.level = -n;
            it.cursed = true;
        }
    }
}

Item randomWeapon()
{
    Item it(IK_WPN_FIRST + Random::Int(IK_ARM_FIRST - IK_WPN_FIRST));
    randomLevel(it);
    return it;
}

Item randomArmor()
{
    Item it(IK_ARM_FIRST + Random::Int(IK_ARM_END - IK_ARM_FIRST));
    randomLevel(it);
    return it;
}

// Generator: weapon 15, armor 10, potion 50, scroll 40, gold 50 (+ a little food).
// Strength potions and upgrade scrolls have weight 0 here: they are added
// separately per floor, like Dungeon.posNeeded / souNeeded.
Item randomFloorItem(int depth)
{
    static const float CAT[7] = { 50, 50, 40, 15, 10, 5, 8 };   // seeds, thrown weapons
    // PotionOfHealing, Experience, ToxicGas, ParalyticGas, LiquidFlame, Levitation,
    // Strength, MindVision, Purity, Invisibility, Might, Frost
    static const float POT[12] = { 45, 4, 15, 10, 15, 10, 0, 20, 12, 10, 0, 10 };
    // Identify, Teleport, RemoveCurse, Recharging, MagicMapping, Challenge, Terror,
    // Lullaby, PsionicBlast, MirrorImage, Upgrade, Enchantment
    // (recharging, mirror image and enchantment are 0 until wands/allies exist)
    static const float SCR[12] = { 30, 10, 15, 0, 15, 12, 8, 8, 4, 0, 0, 0 };
    switch (pick(CAT, 7)) {
    case 0: return Item(IK_GOLD, randomGold(depth));
    case 1: return Item(IK_POT_FIRST + pick(POT, 12));
    case 2: return Item(IK_SCR_FIRST + pick(SCR, 12));
    case 3: return randomWeapon();
    case 4: return randomArmor();
    case 6: return randomMissile(depth);
    default: return randomSeed();
    }
}

Item randomMissile(int depth)
{
    // darts everywhere; heavier throwing weapons deeper down
    static const float W[5] = { 40, 20, 18, 8, 14 };
    float w[5];
    for (int i = 0; i < 5; i++) w[i] = W[i];
    if (depth < 4) { w[2] = 0; w[3] = 0; }
    else if (depth < 8) w[3] = 0;
    int k = IK_MSL_FIRST + pick(w, 5);
    Item it(k);
    switch (k) {
    case IK_DART:           it.quantity = Random::IntRange(5, 15); break;
    case IK_SHURIKEN:       it.quantity = Random::IntRange(5, 15); break;
    case IK_JAVELIN:        it.quantity = Random::IntRange(5, 15); break;
    case IK_TOMAHAWK:       it.quantity = Random::IntRange(5, 12); break;
    default:                it.quantity = Random::IntRange(3, 6); break;
    }
    return it;
}

Item randomSeed()
{
    return Item(IK_SEED_FIRST + Random::Int(IK_POT_FIRST - IK_SEED_FIRST));
}

Item randomPotion(bool noStrength)
{
    static const float POT[12] = { 45, 4, 15, 10, 15, 10, 0, 20, 12, 10, 0, 10 };
    (void)noStrength;
    return Item(IK_POT_FIRST + pick(POT, 12));
}

Item randomScroll()
{
    static const float SCR[12] = { 30, 10, 15, 0, 15, 12, 8, 8, 4, 0, 0, 0 };
    return Item(IK_SCR_FIRST + pick(SCR, 12));
}

int itemPrice(const Item& it)
{
    static const int POT[12] = { 30, 80, 40, 40, 40, 35, 100, 35, 50, 40, 200, 50 };
    static const int SCR[12] = { 30, 40, 30, 40, 25, 40, 50, 50, 80, 30, 50, 100 };
    int q = it.quantity;
    switch (it.kind) {
    case IK_GOLD:       return 0;
    case IK_RATION:     return 10 * q;
    case IK_MEAT:       return 5 * q;
    case IK_OVERPRICED: return 20 * q;
    case IK_PASTY:      return 20 * q;
    case IK_DEWDROP:    return 0;
    case IK_DEW_VIAL:   return 50;
    case IK_DART:       return it.quantity * 2;
    case IK_SHURIKEN:   return it.quantity * 15;
    case IK_JAVELIN:    return it.quantity * 15;
    case IK_TOMAHAWK:   return it.quantity * 20;
    case IK_INCENDIARY_DART: return it.quantity * 10;
    }
    if (isSeed(it.kind)) return 10 * q;
    if (isPotion(it.kind)) return POT[it.kind - IK_POT_FIRST] * q;
    if (isScroll(it.kind)) return SCR[it.kind - IK_SCR_FIRST] * q;
    // Weapon.price / Armor.price
    int t = itemInfo(it.kind).tier;
    int price = (isWeapon(it.kind) ? 20 : 10) * (1 << (t - 1));
    if (it.known) {
        if (it.level > 0) price *= (it.level + 1);
        else if (it.level < 0) price /= (1 - it.level);
        if (it.cursed) price /= 2;
    }
    return price < 1 ? 1 : price;
}
