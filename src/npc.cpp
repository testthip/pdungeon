// M6c: NPCs with quests (Sad Ghost, Wandmaker, Blacksmith of Shattered Pixel Dungeon, simplified)
// and the ghost ally that follows the hero and fights.
#include "gameview.h"
#include "terrain.h"
#include "rng.h"
#include "audio.h"

#include <QtCore/QString>
#include <QPainter>

enum { NPC_NONE, NPC_GHOST, NPC_WAND, NPC_SMITH };

static int cheb(int a, int b)
{
    return qMax(qAbs(a % Level::WIDTH - b % Level::WIDTH), qAbs(a / Level::WIDTH - b / Level::WIDTH));
}

void GameView::resetNpc()
{
    for (int i = 0; i < 4; i++) questState[i] = 0;
    questMobId = -1;
    allyOn = false; allyPos = allyFrom = -1; allyDepth = 0; allyMoveT = 1.0f; allyFlip = false;
    npcDlg = 0;
    if (!battleMode) { for (int i = 0; i < VS_COUNT; i++) vsLv[i] = 0; for (int i = 0; i < 5; i++) vsCd[i] = 0; vsPending = 0; }
}

// ------------------------------------------------------------------ placing

void GameView::placeNpc()
{
    int kind = depth == 3 ? NPC_GHOST : depth == 7 ? NPC_WAND : depth == 12 ? NPC_SMITH : NPC_NONE;
    level->npc = -1; level->npcKind = 0;
    if (kind == NPC_NONE || level->bossLayout)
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
    level->npc = cand[Random::Int(cand.size())];
    level->npcKind = kind;
    level->passable[level->npc] = false;
    if (kind == NPC_GHOST && questState[NPC_GHOST] == 0 && questMobId < 0) {
        // the thing the ghost wants dead: a giant crab, sleeping far away
        QList<int> far;
        for (int c = 0; c < Level::LENGTH; c++)
            if (level->passable[c] && cheb(c, level->npc) > 8 && c != level->entrance && level->map[c] == Terrain::EMPTY)
                far << c;
        if (!far.isEmpty()) {
            Mob m;
            m.id = nextMobId++;
            m.type = MOB_CRAB;
            m.pos = m.fromPos = far[Random::Int(far.size())];
            m.HT = m.HP = mobInfo(m.type).HT * 2;
            m.state = MS_SLEEPING;
            m.time = gameTime + Random::Float();
            m.anim.play(mobInfo(m.type).idle);
            mobs().append(m);
            questMobId = m.id;
        }
    }
}

// ------------------------------------------------------------------ dialog

static const char* ACT_NAME[8] = { "รับภารกิจ", "ส่งมอบ", "ไว้ก่อน", "รับอาวุธ", "รับเกราะ", "ให้ผีไปด้วย", "ตีอาวุธ", "ตีเกราะ" };
static const char* ACT_DESC[8] = {
    "ตกลงช่วยทำภารกิจให้",
    "ส่งของที่ขอให้",
    "ยังไม่ทำอะไร ปิดหน้านี้",
    "ดาบ +2 ของที่ผีเก็บไว้",
    "เกราะโซ่ +2 ของที่ผีเก็บไว้",
    "วิญญาณผีจะเดินตามและช่วยสู้ตลอดไป (ไม่รับของ)",
    "อัปเกรดอาวุธที่ถืออยู่ +1 · จ่ายทอง",
    "อัปเกรดเกราะที่ใส่อยู่ +1 · จ่ายทอง"
};

QString GameView::npcActName(int c) { return c >= 0 && c < 8 ? QString::fromUtf8(ACT_NAME[c]) : QString(); }
QString GameView::npcActDesc(int c) { return c >= 0 && c < 8 ? QString::fromUtf8(ACT_DESC[c]) : QString(); }

QString GameView::npcTitle() const
{
    switch (npcDlg) {
    case NPC_GHOST: return QString::fromUtf8("วิญญาณผู้โศกเศร้า");
    case NPC_WAND:  return QString::fromUtf8("พ่อมดเก็บเมล็ด");
    case NPC_SMITH: return QString::fromUtf8("ช่างตีเหล็ก");
    }
    return QString();
}

int GameView::smithCost(bool armorSide) const
{
    int lv = armorSide ? armor.level : weapon.level;
    return 60 * (lv + 2);
}

QString GameView::npcText() const
{
    int st = questState[npcDlg < 4 ? npcDlg : 0];
    switch (npcDlg) {
    case NPC_GHOST:
        if (st == 0) return QString::fromUtf8("\"ช่วยฆ่าปูยักษ์ที่ฆ่าฉันที ฉันจะตอบแทน...\"");
        if (st == 1) return QString::fromUtf8("\"ปูยักษ์ยังอยู่... ได้โปรด\"");
        if (st == 2) return QString::fromUtf8("\"ขอบคุณ! เลือกรางวัลได้ 1 อย่าง\"");
        return QString::fromUtf8("\"ขอบคุณ... ขอให้โชคดี\"");
    case NPC_WAND:
        if (st == 0) return QString::fromUtf8("\"ขอเมล็ดพืช 3 เม็ด (ชนิดไหนก็ได้) แลกกับของวิเศษ\"");
        if (st == 1) return QString::fromUtf8("\"เมล็ดพืช 3 เม็ดล่ะ? (คุณมี %1)\"").arg(seedTotal());
        return QString::fromUtf8("\"ขอบคุณสำหรับเมล็ด!\"");
    case NPC_SMITH:
        return QString::fromUtf8("\"ตีเหล็กให้ · อาวุธ %1 ทอง · เกราะ %2 ทอง (คุณมี %3)\"")
            .arg(smithCost(false)).arg(smithCost(true)).arg(gold);
    }
    return QString();
}

int GameView::seedTotal() const
{
    int n = 0;
    for (int i = 0; i < bag.size(); i++)
        if (bag[i].kind >= IK_SEED_FIRST && bag[i].kind < IK_SEED_FIRST + 7) n += bag[i].quantity;
    return n;
}

QList<int> GameView::npcOptions() const
{
    QList<int> o;
    int st = questState[npcDlg < 4 ? npcDlg : 0];
    switch (npcDlg) {
    case NPC_GHOST:
        if (st == 0) o << 0 << 2;
        else if (st == 2) o << 3 << 4 << 5;
        else o << 2;
        break;
    case NPC_WAND:
        if (st == 0) o << 0 << 2;
        else if (st == 1) o << 1 << 2;
        else o << 2;
        break;
    case NPC_SMITH:
        o << 6 << 7 << 2;
        break;
    }
    return o;
}

void GameView::openNpc()
{
    npcDlg = level->npcKind;
    openChoice(CHOOSE_NPC);
}

#define GIVE(it) do { Item _g = (it); if (!bagAdd(_g)) dropItem(hero.cell(), _g); } while (0)

void GameView::npcDo(int code)
{
    int k = npcDlg;
    switch (code) {
    case 0:
        questState[k] = 1;
        showMessage(k == NPC_GHOST ? QString::fromUtf8("ภารกิจ: ฆ่าปูยักษ์ที่ซ่อนอยู่ในชั้นนี้")
                                   : QString::fromUtf8("ภารกิจ: หาเมล็ดพืช 3 เม็ดมาให้พ่อมด"));
        break;
    case 1:
        if (seedTotal() < 3) {
            showMessage(QString::fromUtf8("เมล็ดพืชยังไม่ครบ 3 เม็ด"));
            break;
        }
        for (int n = 0; n < 3; n++)
            for (int i = 0; i < bag.size(); i++)
                if (bag[i].kind >= IK_SEED_FIRST && bag[i].kind < IK_SEED_FIRST + 7) {
                    if (--bag[i].quantity <= 0) bag.removeAt(i);
                    break;
                }
        GIVE(Item(IK_SCROLL_UPGRADE, 1));
        GIVE(Item(IK_POTION_HEALING, 1));
        questState[k] = 3;
        playSound(SND_MASTERY);
        showMessage(QString::fromUtf8("พ่อมดให้ม้วนอัปเกรดกับยาฟื้นเลือด!"));
        break;
    case 3: {
        Item w(IK_SWORD); w.level = 2; w.known = true;
        GIVE(w);
        questState[k] = 3;
        playSound(SND_MASTERY);
        showMessage(QString::fromUtf8("ได้ดาบ +2 จากผี"));
        break;
    }
    case 4: {
        Item a(IK_MAIL_ARMOR); a.level = 2; a.known = true;
        GIVE(a);
        questState[k] = 3;
        playSound(SND_MASTERY);
        showMessage(QString::fromUtf8("ได้เกราะโซ่ +2 จากผี"));
        break;
    }
    case 5:
        allyOn = true;
        allyDepth = depth;
        allyPos = allyFrom = freeCellNear(hero.cell(), 1, 2);
        if (allyPos < 0) allyPos = allyFrom = hero.cell();
        allyMoveT = 1.0f;
        questState[k] = 3;
        playSound(SND_MASTERY);
        showMessage(QString::fromUtf8("วิญญาณผีเดินตามคุณและช่วยสู้!"));
        break;
    case 6: case 7: {
        bool a = code == 7;
        Item& it = a ? armor : weapon;
        if (a ? !isArmor(armor.kind) : !isWeapon(weapon.kind)) {
            showMessage(QString::fromUtf8("ไม่มีของให้ตี"));
            break;
        }
        if (it.level >= 6) {
            showMessage(QString::fromUtf8("ช่างบอกว่าของชิ้นนี้ตีต่อไม่ได้แล้ว"));
            break;
        }
        int cost = smithCost(a);
        if (gold < cost) {
            showMessage(QString::fromUtf8("ทองไม่พอ (ต้องการ %1)").arg(cost));
            break;
        }
        gold -= cost;
        it.level++;
        it.known = true;
        it.cursed = false;
        playSound(SND_EVOKE);
        showMessage(QString::fromUtf8("ช่างตีเหล็กให้แล้ว เป็น +%1").arg(it.level));
        break;
    }
    }
}

// ------------------------------------------------------------------ the ghost ally

void GameView::allyTurn()
{
    if (!allyOn || dead)
        return;
    if (allyDepth != depth) {                            // follows the hero down the stairs
        allyDepth = depth;
        allyPos = allyFrom = freeCellNear(hero.cell(), 1, 2);
        if (allyPos < 0) allyPos = allyFrom = hero.cell();
        allyMoveT = 1.0f;
    }
    // an enemy next to it: strike
    QVector<Mob>& v = mobs();
    Mob* tgt = 0;
    for (int i = 0; i < v.size(); i++)
        if (v[i].alive && cheb(v[i].pos, allyPos) <= 1 && fov[v[i].pos]) { tgt = &v[i]; break; }
    if (tgt) {
        int dmg = Random::IntRange(2 + heroLvl / 2, 4 + heroLvl);
        addZap(allyPos, tgt->pos, QColor(190, 230, 255));
        if (tgt->pos % Level::WIDTH != allyPos % Level::WIDTH) allyFlip = tgt->pos % Level::WIDTH < allyPos % Level::WIDTH;
        damageMob(*tgt, dmg);
        return;
    }
    // otherwise go toward the nearest enemy in sight, or stay close to the hero
    int goal = -1, best = 99;
    for (int i = 0; i < v.size(); i++)
        if (v[i].alive && fov[v[i].pos] && v[i].state == MS_HUNTING) {
            int d = cheb(v[i].pos, allyPos);
            if (d < best && d <= 6) { best = d; goal = v[i].pos; }
        }
    if (goal < 0 && cheb(allyPos, hero.cell()) > 2) goal = hero.cell();
    if (goal < 0)
        return;
    int bestCell = -1, bestD = cheb(allyPos, goal);
    for (int k = 0; k < 8; k++) {
        static const int DX[8] = {1,-1,0,0,1,1,-1,-1}, DY[8] = {0,0,1,-1,1,-1,1,-1};
        int x = allyPos % Level::WIDTH + DX[k], y = allyPos / Level::WIDTH + DY[k];
        if (!Level::inside(x, y)) continue;
        int c = x + y * Level::WIDTH;
        if (!level->passable[c] || c == hero.cell() || mobAt(c)) continue;
        int d = cheb(c, goal);
        if (d < bestD) { bestD = d; bestCell = c; }
    }
    if (bestCell >= 0) {
        if (bestCell % Level::WIDTH != allyPos % Level::WIDTH) allyFlip = bestCell % Level::WIDTH < allyPos % Level::WIDTH;
        allyFrom = allyPos;
        allyPos = bestCell;
        allyMoveT = 0.0f;
    }
}

// ------------------------------------------------------------------ drawing

void GameView::drawNpcs(QPainter& p, int cx0, int cy0)
{
    if (level->npc >= 0 && level->npcKind > 0 && level->npcKind < 4 && (fov[level->npc] || level->visited[level->npc])) {
        const Sheet& s = npcSheet[level->npcKind];
        int c = level->npc;
        s.draw(p, (c % Level::WIDTH) * TILE + (TILE - s.frameW()) / 2 - cx0,
               (c / Level::WIDTH + 1) * TILE - s.frameH() - cy0, 0);
    }
    if (allyOn && allyDepth == depth && allyPos >= 0 && fov[allyPos]) {
        const Sheet& s = npcSheet[NPC_GHOST];
        float t = allyMoveT > 1.0f ? 1.0f : allyMoveT;
        float x0 = (allyFrom % Level::WIDTH) * TILE, y0 = (allyFrom / Level::WIDTH) * TILE;
        float x1 = (allyPos % Level::WIDTH) * TILE, y1 = (allyPos / Level::WIDTH) * TILE;
        int px = (int)(x0 + (x1 - x0) * t), py = (int)(y0 + (y1 - y0) * t);
        p.setOpacity(0.75);
        s.draw(p, px + (TILE - s.frameW()) / 2 - cx0, py + TILE - s.frameH() - cy0 - 4, 0, allyFlip);
        p.setOpacity(1.0);
    }
}

// ------------------------------------------------------------------ Battle World

void GameView::startBattle()
{
    battleMode = true;
    battleT = battleDrop = 0.0f;
    for (int i = 0; i < VS_COUNT; i++) vsLv[i] = 0;
    for (int i = 0; i < 5; i++) vsCd[i] = 0.0f;
    vsLv[0] = 1;                                         // everyone starts with the whip
    vsPending = 0;
    expMul *= 3.0f;                                      // levels come fast, as in the original
    // the whole map is one big rectangular arena with a few pillars; no stairs
    const int W = Level::WIDTH, H = Level::HEIGHT;
    Level& L = *level;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            bool wall = x < 2 || y < 2 || x > W - 3 || y > H - 3;
            bool pillar = (x == 9 || x == 22) && (y == 9 || y == 22);
            L.map[x + y * W] = wall || pillar ? Terrain::WALL : (Random::Int(9) == 0 ? Terrain::GRASS : Terrain::EMPTY);
        }
    L.entrance = L.exit = (H / 2) * W + W / 2;        // plain floor, only here so nothing indexes -1
    L.shopKeeper = -1; L.altar = -1; L.npc = -1; L.npcKind = 0; L.vault = -1; L.ironKeyCell = -1;
    L.bossLayout = false; L.bossState = 0;
    for (int i = 0; i < Level::LENGTH; i++) { L.visited[i] = true; L.mapped[i] = true; }
    mobs().clear();
    heaps().clear();
    L.buildFlagMaps();
    rebuildTerrainCache();
    warpHero((H / 2) * W + W / 2);
    levitateT = 0;
}

void GameView::giveBattleKit()
{
    int n = 0;
    for (int k = 0; k < 14; k++) {
        Item it = randomFloorItem(1 + Random::Int(10));
        if (it.kind == IK_GOLD) { gold += it.quantity; continue; }
        if (bagAdd(it)) n++;
    }
    gold += 150;
    showMessage(QString::fromUtf8("Battle World! ได้ไอเทมสุ่ม %1 ชิ้น · ศัตรูจะเกิดไม่หยุด · อยู่ให้รอด").arg(n));
}

void GameView::battleTurn(float time)
{
    vsTurn(time);
    int w0 = battleWave();
    battleT += time;
    if (battleWave() != w0)
        showMessage(QString::fromUtf8("คลื่นที่ %1! ศัตรูแรงขึ้น").arg(battleWave()));
    // monsters keep coming, from outside the hero's sight, straight at him
    respawnAcc += time;
    float every = qMax(1.2f, 3.5f - battleWave() * 0.1f);
    if (respawnAcc >= every) {
        respawnAcc = 0.0f;
        int alive = 0;
        QVector<Mob>& v = mobs();
        for (int i = 0; i < v.size(); i++)
            if (v[i].alive) alive++;
        int c = randomRespawnCell();
        if (alive < 25 + battleWave() * 2 && c >= 0) {
            Mob m;
            m.id = nextMobId++;
            m.type = randomMobType(battleWave());
            m.pos = m.fromPos = c;
            m.HT = m.HP = mobInfo(m.type).HT;
            m.state = MS_WANDERING;
            m.target = hero.cell();
            m.time = gameTime + 1.0f;
            m.anim.play(mobInfo(m.type).idle);
            v.append(m);
        }
    }
    // supply drops: a random item lands near the hero
    battleDrop += time;
    if (battleDrop >= 35.0f) {
        battleDrop = 0.0f;
        int cell = freeCellNear(hero.cell(), 2, 4);
        if (cell >= 0 && !heapAt(cell)) {
            Item it = randomFloorItem(battleWave());
            for (int tries = 0; tries < 6 && it.kind == IK_GOLD; tries++) it = randomFloorItem(battleWave());   // gold is worthless here
            dropItem(cell, it);
            showMessage(QString::fromUtf8("มีของตกลงมาใกล้ๆ!"));
        }
    }
}

// ------------------------------------------------------------------ Vampire-Survivors weapons

void GameView::vsOffer()
{
    vsPending--;
    openChoice(CHOOSE_VS);
}

void GameView::vsPick(int id)
{
    if (id < 0 || id >= VS_COUNT) return;
    vsLv[id]++;
    if (id == 5) { heroHT += 15; heroHP = qMin(heroHT, heroHP + 15); }
    showMessage(QString::fromUtf8("%1 เลเวล %2").arg(vsName(id)).arg(vsLv[id]));
    saveGame();
}

void GameView::vsHurt(Mob& m, int dmg, const QColor& col)
{
    addZap(hero.cell(), m.pos, col);
    damageMob(m, dmg);
}

void GameView::vsTurn(float time)
{
    if (dead) return;
    QVector<Mob>& v = mobs();
    int me = hero.cell();
    float mul = vsMul();
    int hl = heroLvl;
    for (int w = 0; w < 5; w++) {
        int L = vsLv[w];
        if (L <= 0) continue;
        static const float CD[5] = { 1.0f, 1.2f, 0.7f, 1.5f, 2.5f };
        vsCd[w] += time;
        if (vsCd[w] < CD[w]) continue;
        vsCd[w] = 0.0f;
        // enemies in sight sorted by distance (small list, simple selection)
        QList<int> near;
        for (int i = 0; i < v.size(); i++)
            if (v[i].alive && fov[v[i].pos]) near << i;
        if (near.isEmpty()) continue;
        for (int a = 0; a < near.size(); a++)
            for (int b = a + 1; b < near.size(); b++)
                if (cheb(v[near[b]].pos, me) < cheb(v[near[a]].pos, me)) PD_LSWAP(near, a, b);
        if (w == 0) {                                   // whip: everything around
            int r = L >= 6 ? 2 : 1;
            int dmg = (int)((3 + 2 * L + hl / 2) * mul);
            for (int k = 0; k < near.size(); k++)
                if (v[near[k]].alive && cheb(v[near[k]].pos, me) <= r) vsHurt(v[near[k]], dmg, QColor(255, 255, 255));
        } else if (w == 1) {                            // magic bolt
            int n = 1 + L / 3, dmg = (int)((4 + 2 * L + hl / 2) * mul);
            for (int k = 0; k < near.size() && k < n; k++)
                if (cheb(v[near[k]].pos, me) <= 8 && v[near[k]].alive) vsHurt(v[near[k]], dmg, QColor(120, 160, 255));
        } else if (w == 2) {                            // garlic aura
            int r = L >= 7 ? 3 : L >= 4 ? 2 : 1;
            int dmg = (int)((1 + L + hl / 4) * mul);
            for (int k = 0; k < near.size(); k++)
                if (v[near[k]].alive && cheb(v[near[k]].pos, me) <= r) vsHurt(v[near[k]], dmg, QColor(190, 255, 170));
        } else if (w == 3) {                            // knives
            int n = 1 + L / 2, dmg = (int)((3 + L + hl / 3) * mul);
            for (int k = 0; k < n; k++) {
                Mob* t = 0;
                for (int j = 0; j < near.size(); j++)
                    if (v[near[j]].alive && cheb(v[near[j]].pos, me) <= 9) { t = &v[near[j]]; break; }
                if (!t) break;
                vsHurt(*t, dmg, QColor(220, 220, 230));
            }
        } else {                                        // lightning on random enemies
            int n = 1 + L / 2, dmg = (int)((8 + 3 * L + hl / 2) * mul);
            for (int k = 0; k < n; k++) {
                int pick = near[Random::Int(near.size())];
                if (v[pick].alive) vsHurt(v[pick], dmg, QColor(255, 240, 100));
            }
        }
    }
}

QString GameView::vsName(int id)
{
    static const char* N[VS_COUNT] = { "แส้หวด", "กระสุนเวท", "กระเทียม", "มีดบิน", "สายฟ้า", "หัวใจแกร่ง", "พลังเกิน" };
    return QString::fromUtf8(N[qBound(0, id, (int)VS_COUNT - 1)]);
}

// ------------------------------------------------------------------ auto loot

// Walk to the nearest item lying on the floor (gold, shop goods and bones are left alone).
void GameView::lootStep()
{
    if (targetCell >= 0)
        return;                           // still walking to the last one
    if (lootTarget >= 0) {                // arrived (or could not): if it is still there, skip it from now on
        if (heapAt(lootTarget) && !lootSkip.contains(lootTarget)) lootSkip << lootTarget;
        lootTarget = -1;
    }
    int best = -1, bd = 9999;
    QList<Heap>& hs = heaps();
    for (int i = 0; i < hs.size(); i++) {
        const Heap& h = hs[i];
        if (h.items.isEmpty() || h.price > 0 || h.bones > 0 || lootSkip.contains(h.pos))
            continue;
        if (!(fov[h.pos] || level->visited[h.pos] || h.seen))
            continue;
        bool wanted = false;
        for (int k = 0; k < h.items.size(); k++)
            if (h.items[k].kind != IK_GOLD) { wanted = true; break; }
        if (!wanted) continue;
        int d = qMax(qAbs(h.pos % Level::WIDTH - hero.x), qAbs(h.pos / Level::WIDTH - hero.y));
        if (d < bd) { bd = d; best = h.pos; }
    }
    if (best < 0) {
        autoLoot = false;
        showMessage(QString::fromUtf8("เก็บไอเทมครบแล้ว"));
        return;
    }
    lootTarget = best;
    autoFight = false;
    attackTarget = -1;
    targetCell = best;
    pickupCell = best;                    // pick it up on arrival
    stepHero();
}
