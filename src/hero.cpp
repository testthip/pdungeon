// hero.cpp - M4: races (DCSS-style), a random trait at the start of every run
// (Rogue Legacy-style), DCSS-style skill training, and the bones of the
// previous hero (Spelunky / Pixel Dungeon Bones.java).
#include "gameview.h"
#ifdef TESTMODE
#define TESTMODE_ON 1
#else
#define TESTMODE_ON 0
#endif
#include "terrain.h"
#include "rng.h"

#include <QPainter>
#include <QApplication>
#include <QtCore/qmath.h>
#include <QtCore/QFile>
#include <QtCore/QDataStream>

struct Perk { const char* name; const char* desc; };

static int clampHT(int ht);

// M6b: subclasses (index 0 unused) and combo moves
static const Perk SUBS[9] = {
    { "", "" },
    { "นักคลั่ง", "ยิ่งเจ็บยิ่งโกรธ · ความโกรธสะสมทำให้ตีแรงขึ้นถึง +50% · เต็มแล้วกด \"คลั่ง\" ได้โล่หนาตามเลือดที่หายไป" },
    { "กลาดิเอเตอร์", "ตีต่อเนื่องสะสมคอมโบ · ใช้ท่า: ตีกระเด็น (2) กระแทก (4) ปัดป้อง (6) บดขยี้ (8) คลั่งฟัน (10)" },
    { "จอมเวทสงคราม", "เวทไหลไปกับคมดาบ · ตีทุกครั้งมีเวทซ้ำเพิ่ม · ตีครบ 3 ครั้งไม้เวทชาร์จ 1" },
    { "จอมมาร", "ไม้เวทติดตราวิญญาณศัตรู · ตีศัตรูที่มีตราแล้วฟื้นเลือดจากความเสียหาย" },
    { "นักลอบสังหาร", "ซุ่มนานขึ้นตีแรงขึ้น · โจมตีศัตรูที่ไม่ทันรู้ตัวได้โบนัสสูงสุด +50% และฆ่าทันทีถ้าเลือดต่ำ" },
    { "นักวิ่งอิสระ", "เดินสะสมโมเมนตัมสูงสุด 10 · กด \"สปีด\" วิ่งเร็ว 2 เท่าและหลบดีขึ้น เท่าจำนวนที่สะสม" },
    { "พลซุ่มยิง", "ของปาและบูมเมอแรงจากระยะไกลไม่สนเกราะศัตรู · ยิงศัตรูที่ไม่ทันรู้ตัวไม่มีพลาด" },
    { "ผู้พิทักษ์ป่า", "มองทะลุหญ้าสูง · เหยียบหญ้าสูงได้เกราะไม้ชั่วคราว" }
};
static const Perk COMBOS[5] = {
    { "ตีกระเด็น (2)", "ตีปกติ แล้วดันศัตรูถอยหลังและทำให้มึนไป 1 เทิร์น · ใช้ได้ครั้งเดียวต่อคอมโบ" },
    { "กระแทก (4)", "ตี + โบนัสตามเกราะของคุณและจำนวนคอมโบ · คอมโบหมด" },
    { "ปัดป้อง (6)", "ศัตรูตัวต่อไปที่โจมตีจะถูกปัดและโดนสวนกลับ · ใช้ได้ครั้งเดียวต่อคอมโบ" },
    { "บดขยี้ (8)", "ตีแรง 25% x คอมโบ และกระจายไปศัตรูข้างเคียง · คอมโบหมด" },
    { "คลั่งฟัน (10)", "ฟัน 3 ครั้ง ครั้งละ 60% ไม่มีพลาด · คอมโบหมด" }
};

QString GameView::subNameOf(int s)
{
    return s > 0 && s < 9 ? QString::fromUtf8(SUBS[s].name) : QString();
}

// M5d: the gods. Index 0 = no god
static const Perk GODS[9] = {
    { "ไม่นับถือเทพ", "เดินทางด้วยตัวเองโดยไม่พึ่งเทพเจ้า" },
    { "ทร็อก", "เทพแห่งความคลั่ง · ฆ่าศัตรูสะสมศรัทธา · พลัง: คลั่ง 15 เทิร์น โจมตีแรงขึ้น และฟื้นเลือด 5 · ศรัทธา 50+ ตีแรงขึ้นถาวร" },
    { "ซอม", "เทพแห่งความโกลาหล · พลัง: ผลลัพธ์สุ่ม อาจดีหรือร้าย · ศรัทธาได้จากการฆ่าและสำรวจ" },
    { "รุ", "เทพแห่งการเสียสละ · พลัง: สละเลือดสูงสุด 3 แลกพลังโจมตีหรือเกราะถาวร · ศรัทธาได้ช้ากว่า" },
    { "โกซาก", "เทพแห่งทองคำ · ได้ทองเพิ่ม 50% · พลัง: จ่ายทองเพื่อฟื้นเลือดเต็มและหายจากพิษ" },
    { "โอคาวารุ", "เทพแห่งการต่อสู้ · พลัง: วีรบุรุษ 20 เทิร์น โจมตีและหลบดีขึ้น · ศรัทธา 50+ หลบดีขึ้นถาวร" },
    { "เวฮูเม็ต", "เทพแห่งเวทมนตร์ · พลัง: ลูกไฟพุ่งใส่ศัตรูที่เห็น ถูกเสมอและไม่สนเกราะ · ศรัทธาใช้น้อย" },
    { "เอลิวิลอน", "เทพแห่งการรักษา · พลัง: ฟื้นเลือดครึ่งหนึ่ง หายพิษ ไฟ และความเชื่องช้า · ศรัทธาได้เร็ว" },
    { "เมคลอบ", "เทพแห่งการสังหาร · พลัง: ระเบิดใส่ศัตรูทุกตัวที่เห็น ฆ่าได้ฟื้นเลือด · ศรัทธาใช้มาก" },
};

QString GameView::godName(int g) { return QString::fromUtf8(GODS[qBound(0, g, 8)].name); }
int GameView::godCost(int g)
{
    static const int C[9] = { 0, 20, 12, 30, 20, 25, 10, 16, 28 };
    return C[qBound(0, g, 8)];
}
void GameView::gainPiety(int n)
{
    if (god <= 0) return;
    if (god == 3) n = (n + 1) / 2;            // Ru is stingy
    if (god == 7) n += n / 2;                 // Elyvilon is generous
    piety = qMin(100, piety + n);
}
void GameView::setGod(int g)
{
    if (god == 4 && g != 4) goldMul /= 1.5f;      // Gozag's gold bonus goes with him
    god = g;
    piety = g ? 30 : 0;
    godT = 0;
    godBuff = 0;
    if (g == 4) goldMul *= 1.5f;              // Gozag: gold favours the devout
}
int GameView::godDmgBonus() const
{
    int b = 0;
    if (god == 1 && piety >= 50) b += 1;
    if (godT > 0 && godBuff == 1) b += 3 + heroLvl / 2;
    if (godT > 0 && godBuff == 2) b += 2;
    return b;
}
int GameView::godDefBonus() const
{
    int b = 0;
    if (god == 5 && piety >= 50) b += 1;
    if (godT > 0 && godBuff == 2) b += 3;
    if (godT > 0 && godBuff == 1) b -= 2;
    return b;
}

static const Perk CLASSES[GameView::CLASS_COUNT] = {
    { "นักรบ",    "แรง +1 · เริ่มด้วยดาบสั้น · กินอาหารแล้วฟื้นเลือด 5" },
    { "จอมเวท",  "เริ่มด้วยสนับมือและไม้เวทลูกศรเวท (3 ประจุ ชาร์จเอง) · กินอาหารได้ประจุคืน 1" },
    { "โจร",      "เริ่มด้วยมีดสั้นและแหวนเงา · ย่องเบา · หลบดีเมื่อใส่เกราะเบา · ค้นหาได้กว้าง 2 ช่อง · หิวช้า" },
    { "นักล่า",    "เลือดเริ่มต้น 15 · มีดสั้นและบูมเมอแรงปาไกล · น้ำค้างฟื้นเลือดมากขึ้น · รู้สึกถึงศัตรูที่อยู่ใกล้แม้ซ่อนหลังกำแพง" },
};

QString GameView::className(int c)
{
    return QString::fromUtf8(CLASSES[c < 0 || c >= CLASS_COUNT ? 0 : c].name);
}

void GameView::reloadHeroSheet()
{
    static const char* F[CLASS_COUNT] = { "warrior", "mage", "rogue", "ranger" };
    static const char* R[RACE_COUNT] = { "", "_dwarf", "_elf", "_halfling", "_orc", "_mummy", "_demon" };
    QString path = QString(":/assets/%1%2.png").arg(F[heroClass < 0 || heroClass >= CLASS_COUNT ? 0 : heroClass])
                       .arg(R[race < 0 || race >= RACE_COUNT ? 0 : race]);
    heroSheet.load(path, 12, 15, SCALE, QRect(0, 0, 252, 105));
}

void GameView::applyClass(int c)
{
    heroClass = c;
    switch (c) {
    case 0:                               // warrior
        heroStr += 1;
        weapon = Item(IK_SHORT_SWORD);
        break;
    case 1:                               // mage
        weapon = Item(IK_KNUCKLES);
        wandCharges = 3;
        break;
    case 2:                               // rogue: Ring of Shadows
        weapon = Item(IK_DAGGER);
        stealthBonus += 1;
        hungerMul *= 0.85f;
        break;
    case 3:                               // huntress
        weapon = Item(IK_DAGGER);
        heroHT -= 5;
        break;
    }
    weapon.known = true;
    heroHT = clampHT(heroHT);
    heroHP = heroHT;
    reloadHeroSheet();
}

static const Perk RACES[GameView::RACE_COUNT] = {
    { "มนุษย์",    "เรียนรู้ไว: ได้ EXP เพิ่ม 20% · ฝึกได้ทุกสกิลเท่ากัน" },
    { "คนแคระ",   "แข็งแรงทนทาน: แรง +1 เลือดสูงสุด +4 แต่หลบ -1 · ถนัดขวาน/กระบองและเกราะ" },
    { "เอลฟ์",     "ว่องไวแม่นยำ: โจมตี +2 หลบ +2 แต่เลือดสูงสุด -4 · ถนัดดาบและหลบ" },
    { "ฮาล์ฟลิ่ง",  "ตัวเล็กย่องเบา: หลบ +3 ศัตรูตื่นยาก หิวช้าลง แต่แรง -1 · ถนัดลอบเร้น" },
    { "ออร์ก",     "นักรบดุดัน: โจมตี +1 เลือดสูงสุด +6 แต่หลบ -2 ได้ EXP น้อยลง 10% · ถนัดขวานและต่อสู้" },
    { "มัมมี่",     "ร่างไร้ชีวิต: เกราะ +1 หิวช้าลงครึ่งหนึ่ง แต่ได้ EXP น้อยลง 10% · ถนัดเกราะ" },
    { "ปีศาจเลือด", "สายเลือดอสูร: ดาเมจ +1 โจมตี +2 แต่เลือดสูงสุด -6 ทองน้อยลง 20% · ถนัดมีดและมือเปล่า" },
};

static const Perk MODES[2] = {
    { "ผจญภัยปกติ", "ลงดันเจียน 26 ชั้น สู้บอส หาของ เล่นตามปกติ" },
    { "Battle World", "ไม่มีบันได · แมพเดียว · ศัตรูเกิดไม่หยุดและแรงขึ้นทุกคลื่น · ได้ไอเทมสุ่มชุดใหญ่ตอนเริ่ม และของตกลงมาเรื่อยๆ · อยู่ให้รอดนานที่สุด" },
};

static const Perk VSW[GameView::VS_COUNT] = {
    { "แส้หวด",      "หวดศัตรูทุกตัวรอบตัวเอง · อัปเกรดแล้วแรงขึ้นและไกลขึ้น" },
    { "กระสุนเวท",   "ยิงใส่ศัตรูที่ใกล้ที่สุดเอง · อัปเกรดแล้วยิงหลายเป้าหมาย" },
    { "กระเทียม",    "ออร่าทำดาเมจศัตรูที่เข้าใกล้ต่อเนื่อง · อัปเกรดแล้วออร่ากว้างขึ้น" },
    { "มีดบิน",      "ปามีดใส่ศัตรูที่ใกล้ที่สุด · อัปเกรดแล้วปาหลายเล่ม" },
    { "สายฟ้า",      "ฟ้าผ่าศัตรูสุ่มที่เห็น ดาเมจสูง · อัปเกรดแล้วผ่าหลายครั้ง" },
    { "หัวใจแกร่ง",  "เลือดสูงสุด +15 และฟื้นเลือด 15 (สูงสุด 5 ระดับ)" },
    { "พลังเกิน",    "ดาเมจอาวุธอัตโนมัติทุกชนิด +15% (สูงสุด 5 ระดับ)" },
};

static const Perk TRAITS[GameView::TRAIT_COUNT] = {
    { "ร่างยักษ์",     "เลือดสูงสุด +8 แต่โจมตี -2" },
    { "แขนเหล็ก",     "แรง +1 แต่เลือดสูงสุด -4" },
    { "ตาเหยี่ยว",     "โจมตี +3 แต่หลบ -1" },
    { "ตัวลื่น",       "หลบ +3 แต่เลือดสูงสุด -3" },
    { "กระเพาะเหล็ก", "หิวช้าลง 30% แต่เลือดสูงสุด -2" },
    { "นักล่าสมบัติ",  "ทองที่เก็บได้ +40% แต่โจมตี -1" },
    { "ฟื้นตัวไว",     "เลือดฟื้นเร็วขึ้นเท่าตัว แต่หิวเร็วขึ้น 20%" },
    { "บ้าบิ่น",       "ดาเมจ +2 ทุกครั้ง แต่หลบ -2" },
    { "ผิวหนา",       "กันดาเมจ +1 เสมอ แต่หิวเร็วขึ้น 20%" },
    { "โชคดี",        "เจอของเพิ่ม 1 ชิ้นทุกชั้น แต่เลือดสูงสุด -3" },
};

// DCSS skills. Names and what one level of each gives.
static const Perk SKILLS[GameView::SK_COUNT] = {
    { "ต่อสู้",      "เลือด +1 ต่อระดับ · โจมตี +1 ทุก 3 ระดับ" },
    { "ดาบ/มีด",    "มีด ดาบสั้น ดาบ ดาบยาว: แม่น ดาเมจ และตีไวขึ้น" },
    { "ขวาน/กระบอง", "กระบอง ขวานศึก ค้อนศึก: แม่น ดาเมจ และตีไวขึ้น" },
    { "ทวน/ไม้พลอง", "ไม้พลอง หอก ง้าว: แม่น ดาเมจ และตีไวขึ้น" },
    { "มือเปล่า",    "มือเปล่าและสนับมือ: ดาเมจ +1 ทุก 2 ระดับ" },
    { "ใส่เกราะ",    "กันดาเมจเพิ่ม · เกราะหนักถ่วงน้อยลง" },
    { "หลบหลีก",    "หลบ +1 ทุก 2 ระดับ (เกราะหนักทำให้หลบยาก)" },
    { "ลอบเร้น",    "ศัตรูตื่นและสังเกตเห็นยากขึ้น" },
    { "ขว้างปา",    "อาวุธขว้าง: ดาเมจ +1 ทุก 3 ระดับ" },
    { "เวทมนตร์",   "ไม้กายสิทธิ์และพลังเทพ: ดาเมจ +1 ทุก 3 ระดับ" },
};

// aptitudes per race (DCSS: each point = learning about 12% faster or slower)
static const int APT[GameView::RACE_COUNT][GameView::SK_COUNT] = {
    //  fight blade axe pole unarm armour dodge stealth throw magic
    {   0,    0,    0,   0,   0,    0,     0,    0 ,    0,    0 },   // human
    {   1,   -1,    2,   0,   0,    2,    -1,   -2 ,    0,    0 },   // dwarf
    {  -1,    2,   -2,   0,   0,   -2,     2,    1 ,    0,    0 },   // elf
    {   0,    1,   -2,  -2,   0,   -1,     2,    3,    2,   -1 },   // halfling
    {   1,   -1,    2,   0,   1,    0,    -2,   -2,    0,   -2 },   // orc
    {  -1,    0,    0,   0,   0,    2,    -2,   -1,   -1,    1 },   // mummy
    {   0,    2,   -1,   0,   2,   -2,     0,    1,   -1,    1 },   // demonspawn
};

QString GameView::raceName(int r) { return QString::fromUtf8(RACES[r < 0 || r >= RACE_COUNT ? 0 : r].name); }
QString GameView::traitName(int t) { return QString::fromUtf8(TRAITS[t < 0 || t >= TRAIT_COUNT ? 0 : t].name); }

void GameView::resetPerks()
{
    race = 0;
    trait = -1;
    heroClass = 0;
    wandCharges = 0;
    wandAcc = 0.0f;
    god = piety = godT = godBuff = 0;
    godOffered = false;
    resetSub();
    resetNpc();
    altarMode = false;
    alchSel[0] = alchSel[1] = alchSel[2] = -1;
    travelDepth = travelTries = 0;
    bonusDmg = bonusDR = critChance = stealthBonus = extraItems = 0;
    hungerMul = expMul = goldMul = 1.0f;
    regenTurns = 10.0f;
    choiceMode = 0;
    choiceOpts.clear();
    resetSkills();
}

static int clampHT(int ht) { return ht < 8 ? 8 : ht; }

void GameView::applyRace(int r)
{
    race = r;
    reloadHeroSheet();
    switch (r) {
    case 0: expMul *= 1.2f; break;
    case 1: heroStr += 1; heroHT += 4; heroDef -= 1; break;
    case 2: heroAtk += 2; heroDef += 2; heroHT -= 4; break;
    case 3: heroDef += 3; stealthBonus += 1; hungerMul *= 0.8f; heroStr -= 1; break;
    case 4: heroAtk += 1; heroHT += 6; heroDef -= 2; expMul *= 0.9f; break;
    case 5: bonusDR += 1; hungerMul *= 0.5f; expMul *= 0.9f; break;
    case 6: bonusDmg += 1; heroAtk += 2; heroHT -= 6; goldMul *= 0.8f; break;
    }
    heroHT = clampHT(heroHT);
    heroHP = heroHT;
}

void GameView::applyTrait(int t)
{
    trait = t;
    switch (t) {
    case 0: heroHT += 8; heroAtk -= 2; break;
    case 1: heroStr += 1; heroHT -= 4; break;
    case 2: heroAtk += 3; heroDef -= 1; break;
    case 3: heroDef += 3; heroHT -= 3; break;
    case 4: hungerMul *= 0.7f; heroHT -= 2; break;
    case 5: goldMul *= 1.4f; heroAtk -= 1; break;
    case 6: regenTurns *= 0.5f; hungerMul *= 1.2f; break;
    case 7: bonusDmg += 2; heroDef -= 2; break;
    case 8: bonusDR += 1; hungerMul *= 1.2f; break;
    case 9: extraItems += 1; heroHT -= 3; break;
    }
    heroHT = clampHT(heroHT);
    heroHP = heroHT;
}

// ------------------------------------------------------------------ test mode
// Only when built with DEFINES += TESTMODE (see PDungeon.pro). Remove it for real play.
static const char* TEST_NAMES[20] = {
    "ลงชั้น +1", "ลงชั้น +5", "ขึ้นชั้น -1", "เลือกสายอาชีพ",
    "เลเวล +5 / เลือดเต็ม", "ของดี (ดาบ+เกราะ)", "อมตะ", "ฆ่าศัตรูทั้งชั้น",
    "วาร์ปหาบอสชั้นนี้", "ไปชั้นบอสถัดไป", "วาร์ปไปบันไดลง", "วาร์ปไปบันไดขึ้น",
    "ไปผี ชั้น 3", "ไปพ่อมด ชั้น 7", "ไปช่างตี ชั้น 12", "เมล็ด 3 + ทอง 1000",
    "เผ่าถัดไป", "เลือกเทพ", "ศรัทธา 100", "เป็น Battle World"
};

// 3 columns x 4 rows, smaller than the skill grid so 12 buttons fit
QRect GameView::testCellRect(int i) const
{
    int w = (vw() - 50) / 4, h = 42;
    return QRect(10 + (i / 5) * (w + 10), 44 + (i % 5) * (h + 4), w, h);
}

void GameView::warpHero(int cell)
{
    if (cell < 0 || !level->passable[cell])
        return;
    hero.place(cell);
    targetCell = -1;
    exploring = false;
    attackTarget = -1;
    autoFight = false;
    updateFov();
    followHero(0.0f, true);
    checkNewEnemies(false);
    autoPickKeys(cell);
    bossStep(cell);
}

// next to the boss of this floor; if it has not come out yet, walk into the
// spot that wakes it (arena / out of the start room)
void GameView::warpToBoss()
{
    QVector<Mob>& v = mobs();
    for (int i = 0; i < v.size(); i++) {
        if (!v[i].alive || !(mobInfo(v[i].type).flags & MF_BOSS))
            continue;
        int c = freeCellNear(v[i].pos, 2, 4);
        if (c < 0) c = freeCellNear(v[i].pos, 1, 3);
        warpHero(c);
        showMessage(QString::fromUtf8("วาร์ปมาหา %1").arg(QString::fromUtf8(mobInfo(v[i].type).name)));
        return;
    }
    Level& L = *level;
    if (L.bossLayout && L.bossKind() >= 2 && !(L.bossState & Level::ST_ENTERED)) {
        int c = -1;
        const int W = Level::WIDTH;
        switch (L.bossKind()) {
        case 2: c = (L.bossB - 1) * W + (L.bossL + L.bossR) / 2; break;
        case 3: c = L.arenaDoor + W; break;
        case 4: c = L.arenaDoor - W; break;
        case 5:
            for (int y = L.homeT + 1; y < L.homeB && c < 0; y++)
                for (int x = L.homeL + 1; x < L.homeR; x++)
                    if (y * W + x != L.entrance) { c = y * W + x; break; }
            break;
        }
        warpHero(c);
        return;
    }
    showMessage(QString::fromUtf8("ชั้นนี้ไม่มีบอส (หรือบอสตายแล้ว)"));
}

void GameView::drawTestPanel(QPainter& p)
{
    p.fillRect(vrect(), QColor(40, 0, 0, 225));
    drawCachedText(p, 2, QRect(0, 4, vw(), 34), QString::fromUtf8("โหมดเทสต์ · ชั้น %1").arg(depth),
                   QColor(255, 160, 140), 21, true, Qt::AlignCenter);
    for (int i = 0; i < 20; i++) {
        QRect r = testCellRect(i);
        p.fillRect(r, i == 6 && godMode ? QColor(40, 110, 50) : QColor(80, 40, 40));
        p.setPen(QColor(200, 140, 120));
        p.drawRect(r.adjusted(0, 0, -1, -1));
        QString t = QString::fromUtf8(TEST_NAMES[i]);
        if (i == 6) t += QString::fromUtf8(godMode ? ": เปิด" : ": ปิด");
        drawCachedText(p, 20 + i, r, t, Qt::white, 14, true, Qt::AlignCenter);
    }
    QRect cr = skillCloseRect();
    p.fillRect(cr.adjusted(2, 2, -2, -2), QColor(110, 80, 40));
    drawCachedText(p, 13, cr, QString::fromUtf8("ปิด"), Qt::white, 18, true, Qt::AlignCenter);
}

void GameView::testTap(const QPoint& pt)
{
    if (skillCloseRect().contains(pt)) {
        choiceMode = 0;
        return;
    }
    for (int i = 0; i < 20; i++) {
        if (!testCellRect(i).contains(pt))
            continue;
        int target = depth;
        switch (i) {
        case 0: target = depth + 1; break;
        case 1: target = depth + 5; break;
        case 2: target = depth - 1; break;
        case 3:
            choiceMode = 0;
            subClass = 0;
            openChoice(CHOOSE_SUBCLASS);
            return;
        case 4:
            heroLvl += 5; heroHT += 25; heroHP = heroHT; heroAtk += 5; heroDef += 5;
            showMessage(QString::fromUtf8("เลเวล %1 · เลือดเต็ม").arg(heroLvl));
            return;
        case 5:
            heroStr += 3;
            weapon = Item(IK_LONGSWORD); weapon.level = 3; weapon.known = true;
            armor = Item(IK_PLATE_ARMOR); armor.level = 3; armor.known = true;
            showMessage(QString::fromUtf8("ได้ดาบยาว+3 เกราะแผ่น+3 แรง +3"));
            return;
        case 6:
            godMode = !godMode;
            return;
        case 7: {
            QVector<Mob>& v = mobs();
            for (int k = 0; k < v.size(); k++)
                if (v[k].alive) killMob(v[k]);
            choiceMode = 0;
            return;
        }
        case 8:
            choiceMode = 0;
            warpToBoss();
            return;
        case 9: {
            int nb = (depth / 5 + 1) * 5;
            if (nb > 25) { showMessage(QString::fromUtf8("ไม่มีบอสชั้นถัดไปแล้ว")); choiceMode = 0; return; }
            choiceMode = 0;
            enterLevel(nb, true);
            warpToBoss();
            return;
        }
        case 10: {
            choiceMode = 0;
            int c = freeCellNear(level->exit, 1, 2);
            warpHero(c >= 0 ? c : level->exit);
            return;
        }
        case 11: {
            choiceMode = 0;
            int c = freeCellNear(level->entrance, 1, 2);
            warpHero(c >= 0 ? c : level->entrance);
            return;
        }
        case 12: case 13: case 14: {
            choiceMode = 0;
            int d = i == 12 ? 3 : i == 13 ? 7 : 12;
            if (!battleMode && depth != d) enterLevel(d, true);
            if (level->npc >= 0) {
                int c = freeCellNear(level->npc, 1, 2);
                warpHero(c);
            } else {
                showMessage(QString::fromUtf8("ชั้นนี้ไม่มี NPC"));
            }
            return;
        }
        case 15: {
            choiceMode = 0;
            Item sd(IK_SEED_FIRST, 3);
            if (!bagAdd(sd)) dropItem(hero.cell(), sd);
            gold += 1000;
            showMessage(QString::fromUtf8("ได้เมล็ดพืช 3 และทอง 1000"));
            return;
        }
        case 16:
            applyRace((race + 1) % RACE_COUNT);
            showMessage(QString::fromUtf8("เผ่า: %1 (ค่าสถานะซ้อนจากเผ่าเดิม)").arg(raceName(race)));
            return;
        case 17:
            choiceMode = 0;
            altarMode = false;
            openChoice(CHOOSE_GOD);
            return;
        case 18:
            if (god > 0) { piety = 100; showMessage(QString::fromUtf8("ศรัทธาเต็ม 100")); }
            else showMessage(QString::fromUtf8("ยังไม่มีเทพ · กด เลือกเทพ ก่อน"));
            return;
        case 19:
            choiceMode = 0;
            startBattle();
            giveBattleKit();
            return;
        }
        target = qBound(1, target, (int)MAX_DEPTH);
        choiceMode = 0;
        if (target != depth)
            enterLevel(target, target > depth);
        return;
    }
}

// ------------------------------------------------------------------ skills

void GameView::resetSkills()
{
    for (int i = 0; i < SK_COUNT; i++) {
        skLvl[i] = skXP[i] = skUse[i] = 0;
        skState[i] = 1;                   // everything trained, as used
    }
    autoTrain = true;
}

// points to go from lvl to lvl+1; about 10 000 points for level 15
int GameView::skillNeed(int lvl)
{
    return 8 * (lvl + 1) * (lvl + 1) + 12;
}

float GameView::skillF(int s) const
{
    if (skLvl[s] >= SK_MAX) return (float)SK_MAX;
    return skLvl[s] + (float)skXP[s] / skillNeed(skLvl[s]);
}

int GameView::weaponSkill() const
{
    switch (weapon.kind) {
    case IK_DAGGER: case IK_SHORT_SWORD: case IK_SWORD: case IK_LONGSWORD: return SK_BLADE;
    case IK_MACE: case IK_BATTLE_AXE: case IK_WAR_HAMMER:                 return SK_AXE;
    case IK_QUARTERSTAFF: case IK_SPEAR: case IK_GLAIVE:                  return SK_POLE;
    default:                                                              return SK_UNARMED;
    }
}

int GameView::aptitude(int s) const
{
    return APT[race < 0 || race >= RACE_COUNT ? 0 : race][s];
}

// every EXP point is worth 10 skill points, shared by the skills in training.
// Auto mode shares them by how much each skill was really used lately.
void GameView::trainSkills(int exp)
{
    float w[SK_COUNT], total = 0.0f;
    for (int pass = 0; pass < 2 && total <= 0.0f; pass++) {
        total = 0.0f;
        for (int i = 0; i < SK_COUNT; i++) {
            float base = skState[i] == 0 || skLvl[i] >= SK_MAX ? 0.0f : skState[i] == 2 ? 2.0f : 1.0f;
            w[i] = (autoTrain && pass == 0) ? base * skUse[i] : base;
            total += w[i];
        }
    }
    if (total <= 0.0f)
        return;
    int sp = exp * 10;
    QStringList ups;
    for (int i = 0; i < SK_COUNT; i++) {
        if (w[i] <= 0.0f)
            continue;
        float apt = 1.0f + 0.12f * aptitude(i);
        int got = (int)(sp * w[i] / total * apt + Random::Float());
        skXP[i] += got;
        int before = skLvl[i];
        while (skLvl[i] < SK_MAX && skXP[i] >= skillNeed(skLvl[i])) {
            skXP[i] -= skillNeed(skLvl[i]);
            skLvl[i]++;
            if (i == SK_FIGHT) {
                heroHT++; heroHP++;
                if (skLvl[i] % 4 == 0) {          // every 4th fighting level: +1 strength, heavy weapons get easier
                    heroStr++;
                    showMessage(QString::fromUtf8("ฝึกสู้จนแข็งแรงขึ้น! แรง +1 (เป็น %1)").arg(heroStr));
                }
            }
        }
        if (skLvl[i] >= SK_MAX) skXP[i] = 0;
        if (skLvl[i] > before)
            ups << QString::fromUtf8("%1 %2").arg(QString::fromUtf8(SKILLS[i].name)).arg(skLvl[i]);
    }
    for (int i = 0; i < SK_COUNT; i++)
        skUse[i] /= 2;                    // older use counts for less
    if (!ups.isEmpty())
        showMessage(QString::fromUtf8("สกิลขึ้น: ") + ups.join(QString::fromUtf8(" · ")));
}

// skill screen: 2 columns x 4 rows, then the auto and close buttons
QRect GameView::skillCellRect(int i) const
{
    int w = (vw() - 30) / 2, h = 40;
    return QRect(10 + (i / 5) * (w + 10), 78 + (i % 5) * (h + 3), w, h);
}

QRect GameView::skillAutoRect() const { return QRect(10, vh() - 52, vw() / 2 - 15, 46); }
QRect GameView::skillCloseRect() const { return QRect(vw() / 2 + 5, vh() - 52, vw() / 2 - 15, 46); }

void GameView::drawSkills(QPainter& p)
{
    p.fillRect(vrect(), QColor(0, 0, 0, 215));
    if (TESTMODE_ON) {
        p.fillRect(testBtnRect(), QColor(150, 40, 40));
        drawCachedText(p, 14, testBtnRect(), QString::fromUtf8("โหมดเทสต์"), Qt::white, 14, true, Qt::AlignCenter);
    }
    drawCachedText(p, 2, QRect(0, 2, vw(), 32), QString::fromUtf8("สกิล · เลเวล %1").arg(heroLvl),
                   QColor(255, 230, 160), 21, true, Qt::AlignCenter);
    drawCachedText(p, 3, QRect(0, 34, vw(), 40),
                   QString::fromUtf8("EXP ที่ได้จะไหลเข้าสกิลที่ฝึก · แตะสกิลเพื่อสลับ ปิด → ฝึก → เน้น (x2)\n"
                                     "อัตโนมัติ = แบ่งให้สกิลที่ใช้จริงบ่อยๆ"),
                   QColor(200, 190, 170), 13, false, Qt::AlignCenter);
    static const char* STATE[3] = { "ปิด", "ฝึก", "เน้น" };
    for (int i = 0; i < SK_COUNT; i++) {
        QRect r = skillCellRect(i);
        QColor bg = skState[i] == 0 ? QColor(45, 45, 45) : skState[i] == 2 ? QColor(110, 80, 20) : QColor(40, 75, 45);
        p.fillRect(r, bg);
        bool cur = (i == weaponSkill());
        p.setPen(cur ? QColor(255, 220, 120) : QColor(120, 110, 90));
        p.drawRect(r.adjusted(0, 0, -1, -1));
        // progress to the next level
        float f = skillF(i) - skLvl[i];
        p.fillRect(r.left() + 2, r.bottom() - 4, (int)((r.width() - 4) * f), 3, QColor(255, 220, 90));
        int apt = aptitude(i);
        QString t = QString::fromUtf8("%1  %2  [%3]%4\n%5")
            .arg(QString::fromUtf8(SKILLS[i].name))
            .arg(skillF(i), 0, 'f', 1)
            .arg(QString::fromUtf8(STATE[skState[i]]))
            .arg(apt == 0 ? QString() : QString::fromUtf8("  ถนัด %1%2").arg(apt > 0 ? "+" : "").arg(apt))
            .arg(QString::fromUtf8(SKILLS[i].desc));
        drawCachedText(p, 24 + i, r.adjusted(6, 1, -6, -4), t,
                       skState[i] == 0 ? QColor(160, 160, 160) : Qt::white, 13, false,
                       Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap);
    }
    QRect ar = skillAutoRect(), cr = skillCloseRect();
    p.fillRect(ar.adjusted(2, 2, -2, -2), autoTrain ? QColor(40, 90, 130) : QColor(60, 60, 60));
    drawCachedText(p, 12, ar, autoTrain ? QString::fromUtf8("ฝึกอัตโนมัติ: เปิด") : QString::fromUtf8("ฝึกอัตโนมัติ: ปิด"),
                   Qt::white, 17, true, Qt::AlignCenter);
    p.fillRect(cr.adjusted(2, 2, -2, -2), QColor(110, 80, 40));
    drawCachedText(p, 13, cr, QString::fromUtf8("ปิด"), Qt::white, 18, true, Qt::AlignCenter);
}

// ------------------------------------------------------------------ choice screen

static QList<int> pickDistinct(int n, int count)
{
    QList<int> all;
    for (int i = 0; i < n; i++) all << i;
    QList<int> out;
    while (out.size() < count && !all.isEmpty())
        out << all.takeAt(Random::Int(all.size()));
    return out;
}

void GameView::openChoice(int mode)
{
    choiceMode = mode;
    choiceOpts.clear();
    if (mode == CHOOSE_CLASS)
        for (int i = 0; i < CLASS_COUNT; i++) choiceOpts << i;
    else if (mode == CHOOSE_RACE)
        choiceOpts = pickDistinct(RACE_COUNT, 4);          // 4 of the 7 bloodlines are offered
    else if (mode == CHOOSE_TRAIT)
        choiceOpts = pickDistinct(TRAIT_COUNT, 3);
    else if (mode == CHOOSE_SUBCLASS) {
        choiceOpts << heroClass * 2 + 1 << heroClass * 2 + 2;
    } else if (mode == CHOOSE_NPC) {
        choiceOpts = npcOptions();
    } else if (mode == CHOOSE_MODE) {
        choiceOpts << 0 << 1;
    } else if (mode == CHOOSE_VS) {
        QList<int> all = pickDistinct(VS_COUNT, VS_COUNT);
        for (int i = 0; i < all.size() && choiceOpts.size() < 3; i++) {
            int id = all[i], mx = id >= 5 ? 5 : 8;
            if (vsLv[id] < mx) choiceOpts << id;
        }
        if (choiceOpts.isEmpty()) { choiceMode = 0; return; }
    } else if (mode == CHOOSE_COMBO) {
        for (int i = 0; i < 5; i++)
            if (comboAvailable(i)) choiceOpts << i;
        if (choiceOpts.isEmpty()) { choiceMode = 0; return; }
    } else if (mode == CHOOSE_GOD) {
        QList<int> pool = pickDistinct(8, 8);
        choiceOpts.clear();
        for (int i = 0; i < pool.size() && choiceOpts.size() < 3; i++)
            if (pool[i] + 1 != god) choiceOpts << pool[i] + 1;
        choiceOpts << 0;
    }

    exploring = false;
    autoFight = false;
    targetCell = -1;
    attackTarget = -1;
    invOpen = false;
}

QRect GameView::choiceRect(int i) const
{
    int n = choiceOpts.size();
    int gap = 8;
    int w = (vw() - 20 - gap * (n - 1)) / n;
    int top = 110, h = vh() - top - 16; if (h > 320) h = 320;
    return QRect(10 + i * (w + gap), top, w, h);
}

QRect GameView::floorCellRect(int d) const
{
    int i = d - 1, cols = 7, gap = 6;
    int w = (vw() - 20 - gap * (cols - 1)) / cols, h = 50;
    return QRect(10 + (i % cols) * (w + gap), 80 + (i / cols) * (h + gap), w, h);
}

QRect GameView::floorCloseRect() const
{
    return QRect(vw() - 100, 40, 90, 32);
}

void GameView::drawFloors(QPainter& p)
{
    p.fillRect(vrect(), QColor(0, 0, 0, 205));
    drawCachedText(p, 2, QRect(0, 40, vw(), 34), QString::fromUtf8("เดินทางไปชั้น"), QColor(255, 230, 160), 21, true, Qt::AlignCenter);
    p.fillRect(floorCloseRect(), QColor(120, 30, 30, 230));
    drawCachedText(p, 3, floorCloseRect(), QString::fromUtf8("ปิด"), Qt::white, 17, true, Qt::AlignCenter);
    for (int d = 1; d <= MAX_DEPTH; d++) {
        QRect r = floorCellRect(d);
        bool seenFloor = levels[d] != 0;
        QColor bg = !seenFloor ? QColor(40, 40, 40) : d == depth ? QColor(130, 100, 30) : QColor(60, 46, 30);
        p.fillRect(r, bg);
        p.setPen(seenFloor ? QColor(150, 120, 70) : QColor(70, 70, 70));
        p.drawRect(r.adjusted(0, 0, -1, -1));
        drawCachedText(p, 4, r, QString::number(d), seenFloor ? Qt::white : QColor(100, 100, 100), 22, true, Qt::AlignCenter);
        if (seenFloor && d % 5 == 0)
            drawCachedText(p, 5, QRect(r.left(), r.bottom() - 18, r.width(), 16), QString::fromUtf8("บอส"), QColor(255, 120, 100), 12, true, Qt::AlignCenter);
    }
    drawCachedText(p, 6, QRect(0, vh() - 30, vw(), 26),
                   QString::fromUtf8("แตะชั้นที่เคยไปแล้ว · เดินเองจนถึง หยุดเมื่อเจอศัตรู"),
                   QColor(200, 190, 170), 14, false, Qt::AlignCenter);
}

void GameView::floorTap(const QPoint& pt)
{
    if (floorCloseRect().contains(pt)) {
        choiceMode = 0;
        return;
    }
    for (int d = 1; d <= MAX_DEPTH; d++) {
        if (!floorCellRect(d).contains(pt) || !levels[d])
            continue;
        choiceMode = 0;
        if (d == depth) {
            showMessage(QString::fromUtf8("คุณอยู่ชั้นนี้แล้ว"));
            return;
        }
        travelDepth = d;
        travelTries = 0;
        showMessage(QString::fromUtf8("เดินทางไปชั้น %1...").arg(d));
        return;
    }
}

// ------------------------------------------------------------------ alchemy (SeedToPotion)

static int potionOfSeed(int seed)
{
    switch (seed) {
    case IK_SEED_FIREBLOOM: return IK_POTION_FLAME;
    case IK_SEED_ICECAP:    return IK_POTION_FROST;
    case IK_SEED_SORROWMOSS:return IK_POTION_TOXIC;
    case IK_SEED_DREAMWEED: return IK_POTION_LEVITATION;
    case IK_SEED_SUNGRASS:  return IK_POTION_HEALING;
    case IK_SEED_EARTHROOT: return IK_POTION_PARALYTIC;
    default:                return IK_POTION_MINDVISION;      // fadeleaf
    }
}

int GameView::seedCount(int kind) const
{
    int n = 0;
    for (int i = 0; i < bag.size(); i++)
        if (bag[i].kind == kind) n += bag[i].quantity;
    return n;
}

QRect GameView::alchSeedRect(int i) const
{
    int w = (vw() - 20 - 6 * 6) / 7;
    return QRect(10 + i * (w + 6), 150, w, 70);
}
QRect GameView::alchSlotRect(int i) const { return QRect(vw() / 2 - 150 + i * 104, 62, 92, 58); }
QRect GameView::alchBrewRect() const { return QRect(vw() / 2 - 150, 250, 140, 48); }
QRect GameView::alchClearRect() const { return QRect(vw() / 2 + 10, 250, 140, 48); }
QRect GameView::alchCloseRect() const { return QRect(vw() - 100, 4, 90, 32); }

void GameView::drawAlchemy(QPainter& p)
{
    p.fillRect(vrect(), QColor(0, 0, 0, 215));
    drawCachedText(p, 2, QRect(10, 4, vw() - 120, 32), QString::fromUtf8("หม้อเล่นแร่แปรธาตุ · ใส่เมล็ด 3 เม็ดเพื่อต้มยา"),
                   QColor(255, 230, 160), 19, true, Qt::AlignLeft | Qt::AlignVCenter);
    p.fillRect(alchCloseRect(), QColor(120, 30, 30, 230));
    drawCachedText(p, 3, alchCloseRect(), QString::fromUtf8("ปิด"), Qt::white, 17, true, Qt::AlignCenter);
    for (int i = 0; i < 3; i++) {
        QRect r = alchSlotRect(i);
        p.fillRect(r, QColor(55, 40, 30));
        p.setPen(QColor(160, 120, 70));
        p.drawRect(r.adjusted(0, 0, -1, -1));
        QString t = alchSel[i] >= 0 ? QString::fromUtf8(itemInfo(alchSel[i]).name) : QString::fromUtf8("ว่าง");
        drawCachedText(p, 4 + i, r, t, alchSel[i] >= 0 ? Qt::white : QColor(120, 120, 120), 15, true, Qt::AlignCenter);
    }
    drawCachedText(p, 8, QRect(10, 124, vw() - 20, 24), QString::fromUtf8("แตะเมล็ดที่มีเพื่อใส่ลงหม้อ"),
                   QColor(200, 190, 170), 14, false, Qt::AlignCenter);
    for (int i = 0; i < 7; i++) {
        int k = IK_SEED_FIRST + i;
        QRect r = alchSeedRect(i);
        int have = seedCount(k);
        for (int j = 0; j < 3; j++) if (alchSel[j] == k) have--;
        p.fillRect(r, have > 0 ? QColor(60, 80, 50) : QColor(40, 40, 40));
        p.setPen(QColor(110, 130, 90));
        p.drawRect(r.adjusted(0, 0, -1, -1));
        drawCachedText(p, 10 + i, QRect(r.left(), r.top() + 6, r.width(), 36), QString::fromUtf8(itemInfo(k).name),
                       have > 0 ? Qt::white : QColor(110, 110, 110), 11, true, Qt::AlignCenter);
        drawCachedText(p, 20 + i, QRect(r.left(), r.top() + 40, r.width(), 24), QString("x%1").arg(have),
                       QColor(255, 230, 140), 15, true, Qt::AlignCenter);
    }
    bool full = alchSel[0] >= 0 && alchSel[1] >= 0 && alchSel[2] >= 0;
    p.fillRect(alchBrewRect(), full ? QColor(40, 110, 60, 235) : QColor(60, 60, 60, 200));
    drawCachedText(p, 30, alchBrewRect(), QString::fromUtf8("ต้มยา"), full ? Qt::white : QColor(140, 140, 140), 20, true, Qt::AlignCenter);
    p.fillRect(alchClearRect(), QColor(90, 60, 30, 230));
    drawCachedText(p, 31, alchClearRect(), QString::fromUtf8("เอาออก"), Qt::white, 20, true, Qt::AlignCenter);
    drawCachedText(p, 32, QRect(10, 306, vw() - 20, 40),
                   QString::fromUtf8("เมล็ดชนิดเดียวกัน 3 เม็ดได้ยาของชนิดนั้น · ผสมต่างชนิดมีโอกาสได้ยาสุ่ม"),
                   QColor(200, 190, 170), 14, false, Qt::AlignCenter);
}

void GameView::alchemyTap(const QPoint& pt)
{
    if (alchCloseRect().contains(pt)) {
        choiceMode = 0;
        return;
    }
    if (alchClearRect().contains(pt)) {
        alchSel[0] = alchSel[1] = alchSel[2] = -1;
        return;
    }
    if (alchBrewRect().contains(pt)) {
        brewPotion();
        return;
    }
    for (int i = 0; i < 3; i++)                     // tap a slot to take the seed back out
        if (alchSlotRect(i).contains(pt)) { alchSel[i] = -1; return; }
    for (int i = 0; i < 7; i++) {
        if (!alchSeedRect(i).contains(pt)) continue;
        int k = IK_SEED_FIRST + i;
        int have = seedCount(k);
        for (int j = 0; j < 3; j++) if (alchSel[j] == k) have--;
        if (have <= 0) return;
        for (int j = 0; j < 3; j++)
            if (alchSel[j] < 0) { alchSel[j] = k; return; }
        return;
    }
}

// Potion.SeedToPotion.brew
void GameView::brewPotion()
{
    if (alchSel[0] < 0 || alchSel[1] < 0 || alchSel[2] < 0) {
        showMessage(QString::fromUtf8("ต้องใส่เมล็ดให้ครบ 3 เม็ด"));
        return;
    }
    QList<int> kinds;
    for (int j = 0; j < 3; j++) {
        if (!kinds.contains(alchSel[j])) kinds << alchSel[j];
        for (int i = 0; i < bag.size(); i++)
            if (bag[i].kind == alchSel[j]) {
                if (--bag[i].quantity <= 0) bag.removeAt(i);
                break;
            }
    }
    int result;
    if ((kinds.size() == 2 && Random::Int(4) == 0) || (kinds.size() == 3 && Random::Int(2) == 0)) {
        static const int POOL[9] = { IK_POTION_HEALING, IK_POTION_TOXIC, IK_POTION_PARALYTIC, IK_POTION_FLAME,
                                     IK_POTION_LEVITATION, IK_POTION_MINDVISION, IK_POTION_PURITY,
                                     IK_POTION_INVISIBILITY, IK_POTION_FROST };
        result = POOL[Random::Int(9)];
    } else {
        result = potionOfSeed(kinds[Random::Int(kinds.size())]);
    }
    alchSel[0] = alchSel[1] = alchSel[2] = -1;
    choiceMode = 0;
    if (!bagAdd(Item(result)))
        dropItem(hero.cell(), Item(result));
    playSound(SND_DRINK);
    showMessage(QString::fromUtf8("ต้มได้ %1!").arg(QString::fromUtf8(itemInfo(result).name)));
    heroSpend(1.0f);
}

// The god and subclass cards hold long Thai text; shaping it takes seconds on the phone, so it is
// drawn into the text cache a little at a time before the screen is needed (one string per call).
void GameView::warmChoiceCards()
{
    if (battleMode && warmK < 22) warmK = 22;       // no subclass in Battle World; weapon cards first
    int k = warmK;
    if (k < 18) {                                   // the 9 god cards: name + description (4 cards on screen)
        if (heroLvl < 2 || godOffered) return;
        const Perk& pk = GODS[k / 2];
        const int w = (vw() - 20 - 8 * 3) / 4, h = vh() - 110 - 16;
        if (k % 2 == 0)
            textPixmap(QString::fromUtf8(pk.name), QColor(255, 220, 120), w - 8, 34, 17, true, Qt::AlignHCenter | Qt::AlignVCenter, false);
        else
            textPixmap(QString::fromUtf8(pk.desc), QColor(230, 220, 200), w - 16, h - 52, 14, false,
                       Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, false);
    } else if (k < 22) {                            // the two subclass cards of this class
        if (depth < 4 || subClass != 0) return;
        const Perk& pk = SUBS[heroClass * 2 + 1 + (k - 18) / 2];
        const int w = (vw() - 20 - 8) / 2, h = vh() - 110 - 16;
        if (k % 2 == 0)
            textPixmap(QString::fromUtf8(pk.name), QColor(255, 220, 120), w - 8, 34, 19, true, Qt::AlignHCenter | Qt::AlignVCenter, false);
        else
            textPixmap(QString::fromUtf8(pk.desc), QColor(230, 220, 200), w - 16, h - 52, 14, false,
                       Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, false);
    } else if (k < 36) {                            // Battle World weapon cards (3 on screen)
        if (!battleMode) return;
        const Perk& pk = VSW[(k - 22) / 2];
        const int w = (vw() - 20 - 8 * 2) / 3, h = vh() - 110 - 16;
        if (k % 2 == 0)
            textPixmap(QString::fromUtf8(pk.name) + QString::fromUtf8("  Lv 1"), QColor(255, 220, 120), w - 8, 34, 19, true, Qt::AlignHCenter | Qt::AlignVCenter, false);
        else
            textPixmap(QString::fromUtf8(pk.desc), QColor(230, 220, 200), w - 16, h - 52, 14, false,
                       Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, false);
    } else {
        return;
    }
    warmK++;
}

// ------------------------------------------------------------------ character status screen

void GameView::drawStatus(QPainter& p)
{
    p.fillRect(vrect(), QColor(0, 0, 0, 225));
    QString who = className(heroClass) + QString::fromUtf8(" · ") + raceName(race);
    if (subClass > 0) who += QString::fromUtf8(" · ") + subNameOf(subClass);
    drawCachedText(p, 2, QRect(10, 4, vw() - 120, 32), QString::fromUtf8("สถานะตัวละคร · ") + who,
                   QColor(255, 230, 160), 19, true, Qt::AlignLeft | Qt::AlignVCenter);
    QRect cr(vw() - 100, 4, 90, 32);
    p.fillRect(cr, QColor(120, 30, 30, 230));
    drawCachedText(p, 3, cr, QString::fromUtf8("ปิด"), Qt::white, 17, true, Qt::AlignCenter);

    // numbers
    QStringList L, R;
    L << QString::fromUtf8("เลเวล %1 · ประสบการณ์ %2/%3").arg(heroLvl).arg(heroExp).arg(heroMaxExp());
    L << QString::fromUtf8("เลือด %1/%2 · ฟื้น 1 ต่อ %3 เทิร์น").arg(heroHP).arg(heroHT).arg((int)regenTurns);
    int enc = isWeapon(weapon.kind) ? weapon.strReq() - heroStr : 0;
    L << QString::fromUtf8("แรง %1 · อาวุธต้องการ %2%3").arg(heroStr)
            .arg(isWeapon(weapon.kind) ? weapon.strReq() : 0)
            .arg(enc > 0 ? QString::fromUtf8(" (หนักไป %1)").arg(enc) : QString());
    L << QString::fromUtf8("ความแม่น %1 · หลบหลีก %2").arg(heroAttackSkill()).arg(heroDefenseSkill());
    if (isWeapon(weapon.kind))
        L << QString::fromUtf8("ดาเมจ %1-%2 · ตีทุก %3 เทิร์น").arg(weapon.minDamage() + bonusDmg).arg(weapon.maxDamage() + bonusDmg)
                .arg(QString::number(heroAttackDelay(), 'f', 1));
    else
        L << QString::fromUtf8("ตัวเปล่า · ดาเมจ 1-%1").arg(heroStr > 10 ? heroStr - 9 : 1);
    L << QString::fromUtf8("เกราะลดดาเมจ 0-%1").arg(heroDR());
    L << QString::fromUtf8("ทอง %1 · ฆ่าศัตรู %2 · เทิร์น %3").arg(gold).arg(kills).arg(turns);
    if (god > 0)
        L << QString::fromUtf8("เทพ %1 · ศรัทธา %2").arg(godName(god)).arg(piety);
    if (subClass == 0 && depth >= 1)
        L << QString::fromUtf8("สายย่อย: ยังไม่ได้เลือก (ฆ่าเท็งงุที่ชั้น 10)");

    // conditions
    R << QString::fromUtf8("สถานะ:");
    QString h = hunger >= 360.0f ? QString::fromUtf8("อดอยาก!") : hunger >= 260.0f ? QString::fromUtf8("หิว") : QString::fromUtf8("อิ่ม");
    R << QString::fromUtf8("• ความหิว: %1").arg(h);
    if (burnT > 0) R << QString::fromUtf8("• ติดไฟ %1 เทิร์น").arg(burnT);
    if (poisonT > 0) R << QString::fromUtf8("• ติดพิษ %1 เทิร์น").arg(poisonT);
    if (heroParalyzeT > 0) R << QString::fromUtf8("• ถูกตรึง %1 เทิร์น").arg(heroParalyzeT);
    if (rootT > 0) R << QString::fromUtf8("• ติดราก %1 เทิร์น").arg(rootT);
    if (slowT > 0) R << QString::fromUtf8("• ช้าลง %1 เทิร์น").arg(slowT);
    if (confuseT > 0) R << QString::fromUtf8("• มึนงง %1 เทิร์น").arg(confuseT);
    if (levitateT > 0) R << QString::fromUtf8("• ลอยตัว %1 เทิร์น").arg(levitateT);
    if (mindT > 0) R << QString::fromUtf8("• เห็นความคิดศัตรู %1 เทิร์น").arg(mindT);
    if (invisT > 0) R << QString::fromUtf8("• ล่องหน %1 เทิร์น").arg(invisT);
    if (godBuff > 0 && godT > 0) R << QString::fromUtf8("• พลังเทพ %1 เทิร์น").arg(godT);
    if (barkT > 0) R << QString::fromUtf8("• เกราะไม้ %1 เทิร์น").arg(barkT);
    if (freerunT > 0) R << QString::fromUtf8("• วิ่งเร็ว %1 เทิร์น").arg(freerunT);
    if (rageState == 1) R << QString::fromUtf8("• คลั่ง (โล่ %1)").arg(rageShield);
    if (comboN > 0) R << QString::fromUtf8("• คอมโบ %1").arg(comboN);
    if (earthArmor > 0) R << QString::fromUtf8("• เกราะดิน %1").arg(earthArmor);
    if (R.size() == 2) R << QString::fromUtf8("• ปกติ");

    int y = 44;
    for (int i = 0; i < L.size(); i++, y += 30)
        drawCachedText(p, 100 + i, QRect(12, y, vw() / 2 + 40, 28), L[i], i == 2 && enc > 0 ? QColor(255, 170, 120) : Qt::white, 15, i == 0, Qt::AlignLeft | Qt::AlignVCenter);
    y = 44;
    for (int i = 0; i < R.size() && i < 10; i++, y += 28)
        drawCachedText(p, 130 + i, QRect(vw() / 2 + 60, y, vw() / 2 - 70, 26), R[i], i == 0 ? QColor(255, 230, 160) : Qt::white, 15, i == 0, Qt::AlignLeft | Qt::AlignVCenter);
    drawCachedText(p, 150, QRect(10, vh() - 34, vw() - 20, 28),
                   QString::fromUtf8("ฝึกสกิล \"สู้\" ทุก 4 เลเวล แรง +1 · ยาเพิ่มแรงก็ได้"),
                   QColor(200, 190, 170), 13, false, Qt::AlignCenter);
}

void GameView::drawChoice(QPainter& p)
{
    if (choiceMode == CHOOSE_STATUS) {
        drawStatus(p);
        return;
    }
    if (choiceMode == CHOOSE_ALCHEMY) {
        drawAlchemy(p);
        return;
    }
    if (choiceMode == CHOOSE_FLOOR) {
        drawFloors(p);
        return;
    }
    if (choiceMode == CHOOSE_SKILL) {
        drawSkills(p);
        return;
    }
    if (choiceMode == CHOOSE_TEST) {
        drawTestPanel(p);
        return;
    }
    if (choiceMode == CHOOSE_CLASS) {
        drawClassSelect(p);
        return;
    }
    p.fillRect(vrect(), QColor(0, 0, 0, 190));
    QString title, sub;
    if (choiceMode == CHOOSE_VS) {
        title = QString::fromUtf8("เลเวลอัป! เลือกอาวุธ");
        sub = QString::fromUtf8("อาวุธทำงานเองอัตโนมัติ · เลือกใหม่หรืออัปเกรดของเดิม");
    } else if (choiceMode == CHOOSE_MODE) {
        title = QString::fromUtf8("เลือกโหมดเกม");
        sub = QString::fromUtf8("เริ่มต้นฮีโร่คนใหม่");
    } else if (choiceMode == CHOOSE_CLASS) {
        title = QString::fromUtf8("เลือกอาชีพ");
        sub = QString::fromUtf8("ฮีโร่คนใหม่ลงสู่ดันเจียน");
    } else if (choiceMode == CHOOSE_RACE) {
        title = QString::fromUtf8("เลือกเผ่าของฮีโร่");
        sub = QString::fromUtf8("ฮีโร่คนใหม่ลงสู่ดันเจียน");
    } else if (choiceMode == CHOOSE_GOD) {
        title = QString::fromUtf8("เทพเจ้าทรงเรียกหา");
        sub = altarMode && god > 0
            ? QString::fromUtf8("เปลี่ยนเทพที่แท่นบูชา · ค่าธรรมเนียม %1 ทอง · ศรัทธาเริ่มใหม่ที่ 30").arg(50 * depth)
            : QString::fromUtf8("เลือกเทพที่จะนับถือ");
    } else if (choiceMode == CHOOSE_SUBCLASS) {
        title = QString::fromUtf8("เส้นทางสายอาชีพ");
        sub = QString::fromUtf8("เท็งงุทิ้งหน้ากากแห่งความเชี่ยวชาญไว้ · เลือกทางของคุณ (เลือกได้ครั้งเดียว)");
    } else if (choiceMode == CHOOSE_NPC) {
        title = npcTitle();
        sub = npcText();
    } else if (choiceMode == CHOOSE_COMBO) {
        title = QString::fromUtf8("ท่าคอมโบ · คอมโบ %1").arg(comboN);
        sub = QString::fromUtf8("เลือกท่าที่จะใช้");
    } else if (choiceMode == CHOOSE_TRAIT) {
        title = QString::fromUtf8("เลือกลักษณะประจำตัว (สุ่มมา 3 แบบ)");
        sub = className(heroClass) + QString::fromUtf8(" · ") + raceName(race);
    }
    drawCachedText(p, 2, QRect(0, 44, vw(), 34), title, QColor(255, 230, 160), 21, true, Qt::AlignCenter);
    drawCachedText(p, 3, QRect(0, 76, vw(), 24), sub, QColor(200, 190, 170), 15, false, Qt::AlignCenter);

    for (int i = 0; i < choiceOpts.size(); i++) {
        QRect r = choiceRect(i);
        p.fillRect(r, QColor(60, 46, 30));
        p.setPen(QColor(150, 120, 70));
        p.drawRect(r.adjusted(0, 0, -1, -1));
        Perk npcPk = { 0, 0 };
        const Perk& pk = choiceMode == CHOOSE_NPC ? npcPk : choiceMode == CHOOSE_MODE ? MODES[choiceOpts[i]] : choiceMode == CHOOSE_VS ? VSW[choiceOpts[i]] : choiceMode == CHOOSE_SUBCLASS ? SUBS[choiceOpts[i]] : choiceMode == CHOOSE_COMBO ? COMBOS[choiceOpts[i]]
                       : choiceMode == CHOOSE_GOD ? GODS[choiceOpts[i]] : choiceMode == CHOOSE_CLASS ? CLASSES[choiceOpts[i]]
                       : choiceMode == CHOOSE_RACE ? RACES[choiceOpts[i]]
                       : TRAITS[choiceOpts[i]];
        bool cancelOpt = choiceMode == CHOOSE_GOD && altarMode && god > 0 && choiceOpts[i] == 0;
        QString nm = choiceMode == CHOOSE_NPC ? npcActName(choiceOpts[i]) : QString::fromUtf8(pk.name);
        QString ds = choiceMode == CHOOSE_NPC ? npcActDesc(choiceOpts[i]) : QString::fromUtf8(pk.desc);
        if (choiceMode == CHOOSE_VS) {
            nm += QString::fromUtf8("  Lv %1").arg(vsLv[choiceOpts[i]] + 1);
            if (vsLv[choiceOpts[i]] == 0) nm += QString::fromUtf8(" (ใหม่)");
        }
        drawCachedText(p, 24 + i * 2, QRect(r.left() + 4, r.top() + 8, r.width() - 8, 34),
                       cancelOpt ? QString::fromUtf8("ยกเลิก") : nm, QColor(255, 220, 120), choiceOpts.size() > 3 ? 17 : 19, true,
                       Qt::AlignHCenter | Qt::AlignVCenter);
        drawCachedText(p, 25 + i * 2, QRect(r.left() + 8, r.top() + 46, r.width() - 16, r.height() - 52),
                       cancelOpt ? QString::fromUtf8("ไม่เปลี่ยนเทพ · ไม่เสียทอง") : ds, QColor(230, 220, 200), 14, false,
                       Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap);
    }
}

void GameView::choiceTap(const QPoint& pt)
{
    if (choiceMode == CHOOSE_STATUS) {
        choiceMode = 0;                    // any tap closes it
        return;
    }
    if (choiceMode == CHOOSE_ALCHEMY) {
        alchemyTap(pt);
        return;
    }
    if (choiceMode == CHOOSE_FLOOR) {
        floorTap(pt);
        return;
    }
    if (choiceMode == CHOOSE_TEST) {
        testTap(pt);
        return;
    }
    if (choiceMode == CHOOSE_SKILL && TESTMODE_ON && testBtnRect().contains(pt)) {
        choiceMode = CHOOSE_TEST;
        return;
    }
    if (choiceMode == CHOOSE_SKILL) {
        for (int i = 0; i < SK_COUNT; i++)
            if (skillCellRect(i).contains(pt)) {
                skState[i] = (skState[i] + 1) % 3;
                return;
            }
        if (skillAutoRect().contains(pt))
            autoTrain = !autoTrain;
        else if (skillCloseRect().contains(pt))
            choiceMode = 0;
        return;
    }
    if (choiceMode == CHOOSE_CLASS && classSelectTap(pt))
        return;
    for (int i = 0; i < choiceOpts.size(); i++) {
        if (choiceMode == CHOOSE_CLASS || !choiceRect(i).contains(pt))
            continue;
        int v = choiceOpts[i];
        if (choiceMode == CHOOSE_NPC) {
            choiceMode = 0;
            if (v != 2) { npcDo(v); saveGame(); }
            return;
        }
        if (choiceMode == CHOOSE_SUBCLASS) {
            choiceMode = 0;
            setSubclass(v);
            saveGame();
            return;
        }
        if (choiceMode == CHOOSE_COMBO) {
            choiceMode = 0;
            comboMove(v);
            return;
        }
        if (choiceMode == CHOOSE_GOD) {
            choiceMode = 0;
            if (altarMode && god > 0) {                  // changing god costs gold
                if (v == 0) { altarMode = false; return; }
                int fee = 50 * depth;
                if (gold < fee) {
                    showMessage(QString::fromUtf8("ทองไม่พอสำหรับค่าธรรมเนียม %1").arg(fee));
                    altarMode = false;
                    return;
                }
                gold -= fee;
            }
            altarMode = false;
            setGod(v);
            showMessage(v ? QString::fromUtf8("คุณนับถือ%1 · ปุ่มพลังเทพอยู่ข้างปุ่มสกิล").arg(godName(v))
                          : QString::fromUtf8("คุณเลือกเดินทางโดยไม่นับถือเทพ"));
            saveGame();
            return;
        }
        if (choiceMode == CHOOSE_VS) {
            choiceMode = 0;
            vsPick(v);
            return;
        }
        if (choiceMode == CHOOSE_MODE) {
            if (v == 1) startBattle();
            openChoice(CHOOSE_CLASS);
            return;
        }
        if (choiceMode == CHOOSE_CLASS) {
            applyClass(v);
            openChoice(CHOOSE_RACE);
            return;
        }
        if (choiceMode == CHOOSE_RACE) {
            applyRace(v);
            openChoice(CHOOSE_TRAIT);
            return;
        }
        applyTrait(v);
        choiceMode = 0;
        if (battleMode) giveBattleKit();
        showMessage(QString::fromUtf8("%1 · %2 · %3 · ขอให้โชคดี!").arg(className(heroClass)).arg(raceName(race)).arg(traitName(trait)));
        saveGame();
        return;
    }
}

// ------------------------------------------------------------------ bones

static const quint32 BONES_MAGIC = 0x504e4231;   // "PNB1"

static QString bonesPath()
{
    QString p = GameView::savePath();
    return p.left(p.lastIndexOf('/') + 1) + "bones.dat";
}

// Bones.leave: one of the dead hero's things waits on the floor where he died
void GameView::leaveBones()
{
    QList<Item> cand;
    if (isWeapon(weapon.kind) && (weapon.level > 0 || itemInfo(weapon.kind).tier > 1)) cand << weapon;
    if (isArmor(armor.kind) && (armor.level > 0 || itemInfo(armor.kind).tier > 1)) cand << armor;
    for (int i = 0; i < bag.size(); i++)
        if (bag[i].kind != IK_DEW_VIAL && !isFood(bag[i].kind)) cand << bag[i];
    Item it;
    if (cand.isEmpty()) {
        if (gold <= 0) return;
        it = Item(IK_GOLD, gold);
    } else {
        it = cand[Random::Int(cand.size())];
        if (it.stackable()) it.quantity = 1;
        it.known = false;                 // who knows what it is now
        it.cursed = it.level < 0;
    }
    QFile f(bonesPath());
    if (!f.open(QIODevice::WriteOnly))
        return;
    QDataStream s(&f);
    s.setVersion(QDataStream::Qt_4_7);
    s << BONES_MAGIC << (qint32)deathDepth << (qint32)race << (qint32)heroLvl
      << (qint32)it.kind << (qint32)it.quantity << (qint32)it.level << it.cursed;
}

// read at the start of a run; the file is used up once the floor is made
void GameView::loadBones()
{
    bonesDepth = -1;
    QFile f(bonesPath());
    if (!f.open(QIODevice::ReadOnly))
        return;
    QDataStream s(&f);
    s.setVersion(QDataStream::Qt_4_7);
    quint32 magic;
    qint32 d, r, l, k, q, lv;
    bool cu;
    s >> magic >> d >> r >> l >> k >> q >> lv >> cu;
    if (s.status() != QDataStream::Ok || magic != BONES_MAGIC || k < 0 || k >= IK_KINDS)
        return;
    bonesDepth = d;
    bonesInfo = r * 1000 + l;
    bonesItem = Item(k, q);
    bonesItem.level = lv;
    bonesItem.cursed = cu;
    bonesItem.known = (k == IK_GOLD) || !(isWeapon(k) || isArmor(k));
}

void GameView::placeBones()
{
    if (bonesDepth != depth)
        return;
    for (int tries = 0; tries < 300; tries++) {
        int c = Random::Int(Level::LENGTH);
        if (!level->passable[c] || level->avoid[c] || level->pit[c] || heapAt(c) || inShop(c)
            || c == level->entrance || c == level->exit)
            continue;
        dropItem(c, bonesItem);
        heapAt(c)->bones = bonesInfo;
        break;
    }
    bonesDepth = -1;
    QFile::remove(bonesPath());
}

QString GameView::bonesText(int info) const
{
    return QString::fromUtf8("ซากของ%1 เลเวล %2 ผู้มาก่อนคุณ")
        .arg(raceName(info / 1000)).arg(info % 1000);
}


// ------------------------------------------------------------------ title + hero select (M7c)

static void drawBtn(QPainter& p, const QRect& r, const QColor& bg, const QColor& edge)
{
    p.fillRect(r, bg);
    p.setPen(edge);
    p.drawRect(r.adjusted(0, 0, -1, -1));
}

void GameView::drawTitle(QPainter& p)
{
    const int W = vw(), H = vh();
    p.fillRect(vrect(), QColor(8, 6, 6));
    // a pair of red eyes watching from the dark, blinking now and then
    {
        float ph = titleT - (int)(titleT / 5.0f) * 5.0f;
        bool blink = ph > 4.7f;
        int ex = W / 2, ey = H / 5 + 40;
        float glow = 0.75f + 0.25f * qSin(titleT * 2.0f);
        for (int s = -1; s <= 1; s += 2) {
            int x = ex + s * 34;
            if (blink) { p.fillRect(x - 12, ey, 24, 3, QColor(200, 30, 20)); continue; }
            p.fillRect(x - 14, ey - 8, 28, 16, QColor(90, 10, 10, (int)(120 * glow)));
            p.fillRect(x - 10, ey - 5, 20, 10, QColor(230, 35, 25));
            p.fillRect(x - 5, ey - 3, 10, 6, QColor(255, 150, 110));
        }
    }
    drawCachedText(p, 0, QRect(0, H / 5 + 70, W, 60), QString::fromUtf8("PDungeon"), QColor(255, 210, 110), 46, true, Qt::AlignCenter);
    drawCachedText(p, 1, QRect(0, H / 5 + 128, W, 28), QString::fromUtf8("ดันเจียนพิกเซล"), QColor(190, 170, 140), 16, false, Qt::AlignCenter);

    titleBtnN = 0;
    if (hasSave) titleBtnId[titleBtnN++] = 0;
    titleBtnId[titleBtnN++] = 1;
    titleBtnId[titleBtnN++] = 2;
    int bw = W < 420 ? W - 60 : 340, bh = 54, gap = 14;
    int y0 = H / 2 + 20;
    if (H < 420) { y0 = H / 5 + 168; bh = 44; gap = 8; }
    for (int i = 0; i < titleBtnN; i++) {
        QRect r((W - bw) / 2, y0 + i * (bh + gap), bw, bh);
        titleBtn[i] = r;
        int id = titleBtnId[i];
        QString t = id == 0 ? QString::fromUtf8("เล่นต่อ") : id == 1 ? QString::fromUtf8("เข้าดันเจียนใหม่") : QString::fromUtf8("ออก");
        if (id == 0) drawBtn(p, r, QColor(150, 100, 30), QColor(255, 210, 110));
        else if (id == 1) drawBtn(p, r, QColor(60, 46, 30), QColor(150, 120, 70));
        else drawBtn(p, r, QColor(60, 24, 24), QColor(140, 60, 60));
        drawCachedText(p, 2 + i, r, t, QColor(255, 240, 210), 20, true, Qt::AlignCenter);
    }
    drawCachedText(p, 6, QRect(0, H - 34, W, 24), QString::fromUtf8("PDungeon 0.7 · ภาคแปลงจาก Pixel Dungeon"), QColor(120, 110, 95), 12, false, Qt::AlignCenter);
}

void GameView::titleTap(const QPoint& pt)
{
    for (int i = 0; i < titleBtnN; i++) {
        if (!titleBtn[i].contains(pt))
            continue;
        int id = titleBtnId[i];
        if (id == 0) {
            titleOpen = false;
        } else if (id == 1) {
            titleOpen = false;
            hasSave = false;
            newGame();
        } else {
            if (hasSave) saveGame();
            qApp->quit();
        }
        return;
    }
}

void GameView::drawClassSelect(QPainter& p)
{
    static const char* F[4] = { "warrior", "mage", "rogue", "ranger" };
    for (int i = 0; i < 4; i++)
        if (classPrev[i].isNull())
            classPrev[i].load(QString(":/assets/%1.png").arg(F[i]), 12, 15, SCALE, QRect(0, 0, 252, 105));
    if (classSel < 0 || classSel >= CLASS_COUNT) classSel = 0;
    const int W = vw(), H = vh();
    const bool land = W > H * 1.2;
    p.fillRect(vrect(), QColor(10, 8, 8));
    drawCachedText(p, 0, QRect(0, 14, W, 34), QString::fromUtf8("เลือกฮีโร่"), QColor(255, 230, 160), 22, true, Qt::AlignCenter);

    // class tabs along the bottom
    int tabH = 62, tabGap = 6;
    int tabW = (W - 20 - tabGap * 3) / 4;
    int tabY = H - tabH - 8;
    for (int i = 0; i < 4; i++) {
        QRect r(10 + i * (tabW + tabGap), tabY, tabW, tabH);
        classTab[i] = r;
        bool sel = i == classSel;
        drawBtn(p, r, sel ? QColor(90, 66, 34) : QColor(40, 32, 24), sel ? QColor(255, 210, 110) : QColor(100, 80, 50));
        const Sheet& sh = classPrev[i];
        if (!sh.isNull()) sh.draw(p, r.left() + 6, r.top() + (tabH - sh.frameH()) / 2, 0);
        drawCachedText(p, 1 + i, QRect(r.left() + 36, r.top(), r.width() - 38, r.height()), className(i),
                       sel ? QColor(255, 230, 160) : QColor(190, 175, 150), 15, true, Qt::AlignCenter);
    }

    // preview sprite, name, description
    int top = 56;
    int goH = 50;
    QRect spriteArea, textArea;
    if (land) {
        spriteArea = QRect(10, top, W / 2 - 20, tabY - top - 44);
        textArea = QRect(W / 2 + 10, top + 6, W / 2 - 20, tabY - top - goH - 24);
        classGoRect = QRect(W / 2 + 10, tabY - goH - 8, W / 2 - 20, goH);
    } else {
        classGoRect = QRect(30, tabY - goH - 12, W - 60, goH);
        textArea = QRect(24, classGoRect.top() - 150, W - 48, 140);
        spriteArea = QRect(10, top, W - 20, textArea.top() - top - 46);
    }
    const Sheet& ps = classPrev[classSel];
    if (!ps.isNull()) {
        int s = qMin(spriteArea.width() / ps.frameW(), spriteArea.height() / ps.frameH());
        if (s < 1) s = 1;
        if (s > 9) s = 9;
        p.fillRect(QRect(spriteArea.center().x() - ps.frameW() * s / 2 - 12, spriteArea.center().y() - ps.frameH() * s / 2 - 12,
                         ps.frameW() * s + 24, ps.frameH() * s + 24), QColor(30, 24, 18));
        p.save();
        p.translate(spriteArea.center().x() - ps.frameW() * s / 2, spriteArea.center().y() - ps.frameH() * s / 2);
        p.scale(s, s);
        ps.draw(p, 0, 0, 0);
        p.restore();
    }
    const Perk& pk = CLASSES[classSel];
    if (land) {
        drawCachedText(p, 6, QRect(spriteArea.left(), spriteArea.bottom() + 4, spriteArea.width(), 34), QString::fromUtf8(pk.name),
                       QColor(255, 220, 120), 22, true, Qt::AlignCenter);
        drawCachedText(p, 7, textArea, QString::fromUtf8(pk.desc), QColor(230, 220, 200), 16, false, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap);
    } else {
        drawCachedText(p, 6, QRect(textArea.left(), spriteArea.bottom() + 6, textArea.width(), 34), QString::fromUtf8(pk.name),
                       QColor(255, 220, 120), 24, true, Qt::AlignCenter);
        drawCachedText(p, 7, textArea, QString::fromUtf8(pk.desc), QColor(230, 220, 200), 16, false, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap);
    }
    drawBtn(p, classGoRect, QColor(150, 100, 30), QColor(255, 210, 110));
    drawCachedText(p, 8, classGoRect, QString::fromUtf8("ลงดันเจียน"), QColor(255, 245, 220), 20, true, Qt::AlignCenter);
}

bool GameView::classSelectTap(const QPoint& pt)
{
    for (int i = 0; i < 4; i++)
        if (classTab[i].contains(pt)) {
            classSel = i;
            return true;
        }
    if (classGoRect.contains(pt)) {
        applyClass(classSel);
        openChoice(CHOOSE_RACE);
        return true;
    }
    return true;      // taps elsewhere do nothing
}
