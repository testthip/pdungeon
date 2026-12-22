// effects.cpp - M3b: potions, scrolls, gas clouds, hero buffs.
// Effects follow Pixel Dungeon (watabou, GPLv3) items/potions/*, items/scrolls/*,
// made simpler where the original needs systems this port does not have yet.
#include "gameview.h"
#include "terrain.h"
#include "rng.h"

#include <QPainter>

enum { KILL_PSIONIC = -2, KILL_GAS = -3, KILL_FIRE = -4, KILL_FALL = -5 };

static int distance(int a, int b)
{
    int dx = a % Level::WIDTH - b % Level::WIDTH;
    int dy = a / Level::WIDTH - b / Level::WIDTH;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    return dx > dy ? dx : dy;
}

void GameView::killerText(QString& s) const
{
    switch (killerType) {
    case KILL_PSIONIC: s = QString::fromUtf8("ม้วนระเบิดจิต"); break;
    case KILL_GAS:     s = QString::fromUtf8("แก๊สพิษ"); break;
    case KILL_FIRE:    s = QString::fromUtf8("ไฟ"); break;
    case KILL_FALL:    s = QString::fromUtf8("ตกเหว"); break;
    case -6:           s = QString::fromUtf8("ความหิว"); break;
    case -7:           s = QString::fromUtf8("พิษ"); break;
    default:
        s = killerType >= 0 ? QString::fromUtf8(mobInfo(killerType).name)
                            : QString::fromUtf8("ไม่ทราบสาเหตุ");
    }
}

// ------------------------------------------------------------------ potions

void GameView::drinkPotion(int kind)
{
    playSound(SND_DRINK);
    switch (kind) {
    case IK_POTION_HEALING:
        heroHP = heroHT;
        heroParalyzeT = 0;
        addFloat(hero.cell(), QString::fromUtf8("เลือดเต็ม"), QColor(120, 255, 120));
        showMessage(QString::fromUtf8("ดื่มยาฟื้นพลัง · รู้สึกดีขึ้นมาก"));
        break;
    case IK_POTION_EXPERIENCE:
        showMessage(QString::fromUtf8("ความรู้ไหลเข้ามาในหัว"));
        gainExp(heroMaxExp() - heroExp);
        break;
    case IK_POTION_TOXIC:
    case IK_POTION_PARALYTIC:
    case IK_POTION_FLAME:
    case IK_POTION_FROST:
        // the flask breaks in your hands (Potion.shatter on the hero's cell)
        showMessage(QString::fromUtf8("ขวดแตกในมือ!"));
        shatter(hero.cell(), kind);
        break;
    case IK_POTION_LEVITATION:
        levitateT = 20;
        showMessage(QString::fromUtf8("ตัวลอยขึ้นจากพื้น · ข้ามเหวและน้ำได้ 20 เทิร์น"));
        break;
    case IK_POTION_STRENGTH:
        heroStr++;
        addFloat(hero.cell(), QString::fromUtf8("แรง +1"), QColor(255, 200, 80));
        showMessage(QString::fromUtf8("แข็งแรงขึ้น! แรงตอนนี้ %1").arg(heroStr));
        break;
    case IK_POTION_MIGHT:
        heroStr++;
        heroHT += 5;
        heroHP += 5;
        addFloat(hero.cell(), QString::fromUtf8("แรง +1"), QColor(255, 200, 80));
        showMessage(QString::fromUtf8("พลังยักษ์! แรง %1 · เลือดสูงสุด %2").arg(heroStr).arg(heroHT));
        break;
    case IK_POTION_MINDVISION:
        mindT = 20;
        showMessage(QString::fromUtf8("รับรู้ถึงมอนสเตอร์ทุกตัวในชั้นนี้"));
        break;
    case IK_POTION_PURITY: {
        int removed = 0;
        for (int t = 0; t < BLOB_COUNT; t++) {
            if (t == CLOUD_FLAME) continue;
            for (int i = 0; i < Level::LENGTH; i++)
                if (blob[t][i] > 0 && distance(i, hero.cell()) <= 5) {
                    blobVol[t] -= blob[t][i];
                    blob[t][i] = 0;
                    removed++;
                }
        }
        heroParalyzeT = 0;
        showMessage(removed ? QString::fromUtf8("อากาศรอบตัวสะอาดบริสุทธิ์")
                            : QString::fromUtf8("รู้สึกสดชื่น"));
        break;
    }
    case IK_POTION_INVISIBILITY:
        invisT = 15;
        showMessage(QString::fromUtf8("ร่างกายจางหายไป · มอนสเตอร์มองไม่เห็นคุณ 15 เทิร์น"));
        break;
    }
}

// Potion.shatter: gas potions seed a Blob where they break (toxic and paralytic
// 1000, liquid flame 2), the others just splash
void GameView::shatter(int cell, int kind)
{
    QColor col(190, 190, 255);
    switch (kind) {
    case IK_POTION_TOXIC:     col = QColor(90, 210, 70);   seedBlob(CLOUD_TOXIC, cell, 1000); break;
    case IK_POTION_PARALYTIC: col = QColor(235, 215, 70);  seedBlob(CLOUD_PARALYTIC, cell, 1000); break;
    case IK_POTION_FLAME:     col = QColor(255, 140, 40);  seedBlob(CLOUD_FLAME, cell, 2); break;
    case IK_POTION_FROST: {
        col = QColor(130, 210, 255);
        // Freezing: everything next to the flask is frozen in place
        if (distance(cell, hero.cell()) <= 1) {
            heroParalyzeT = qMax(heroParalyzeT, 4);
            addFloat(hero.cell(), QString::fromUtf8("แข็ง!"), QColor(150, 220, 255));
        }
        QVector<Mob>& v = mobs();
        for (int i = 0; i < v.size(); i++) {
            if (v[i].alive && distance(v[i].pos, cell) <= 1) {
                v[i].paralyzeT = qMax(v[i].paralyzeT, 6);
                addFloat(v[i].pos, QString::fromUtf8("แข็ง!"), QColor(150, 220, 255));
            }
        }
        showMessage(QString::fromUtf8("ความเย็นจัดแผ่ออกมา"));
        break;
    }
    default:
        showMessage(QString::fromUtf8("ขวดแตก ยาหกเสียเปล่า"));
        break;
    }
    if (fov[cell]) {
        Splash sp; sp.cell = cell; sp.c = col; sp.ms = clock.elapsed();
        splashes.append(sp);              // Splash.at: coloured drops fly out
        playSound(SND_SHATTER);
        makeNoise(cell, 3);               // breaking glass
    }
}

// ------------------------------------------------------------------ blobs (gas, fire)

static bool flamableAt(const Level* L, int c)
{
    return (Terrain::flags[L->map[c]] & Terrain::FLAMABLE) != 0;
}

void GameView::clearBlobs()
{
    for (int b = 0; b < BLOB_COUNT; b++) {
        blobVol[b] = 0;
        for (int i = 0; i < Level::LENGTH; i++) blob[b][i] = 0;
    }
}

// Blob.seed (Fire.seed only lights an empty cell)
void GameView::seedBlob(int type, int cell, int amount)
{
    if (type == CLOUD_FLAME) {
        if (blob[type][cell] == 0) {
            blob[type][cell] = amount;
            blobVol[type] += amount;
            playSound(SND_BURN, 70);
        }
        burnCell(cell);
    } else {
        blob[type][cell] += amount;
        blobVol[type] += amount;
    }
}

// Fire.burn: whoever stands in fire catches it, scrolls on the floor burn up
void GameView::burnCell(int cell)
{
    if (!dead && cell == hero.cell())
        igniteHero();
    Mob* m = mobAt(cell);
    if (m && m->alive)
        igniteMob(*m);
    QList<Heap>& hs = heaps();
    for (int i = 0; i < hs.size(); i++) {
        if (hs[i].pos != cell || hs[i].bones || hs[i].price > 0)
            continue;
        for (int k = hs[i].items.size() - 1; k >= 0; k--)
            if (isScroll(hs[i].items[k].kind))
                hs[i].items.removeAt(k);
        if (hs[i].items.isEmpty())
            hs.removeAt(i);
        break;
    }
}

// Burning.reignite
void GameView::igniteHero()
{
    if (level->water[hero.cell()] || dead)
        return;
    if (burnT <= 0) {
        showMessage(QString::fromUtf8("คุณลุกเป็นไฟ!"));
        playSound(SND_BURN, 80);
    }
    burnT = 8;
}

void GameView::igniteMob(Mob& m)
{
    if (m.type == MOB_ELEMENTAL || m.type == MOB_FIST_BURN)
        return;
    if (level->water[m.pos] && !mobInfo(m.type).flying)
        return;
    m.burnT = 8;
}

// Blob.evolve: every cell becomes the average of itself and its open
// neighbours, minus one
static void spreadGas(const Level* L, int* cur, int& volume, const bool* open)
{
    static int off[Level::LENGTH];
    const int W = Level::WIDTH, H = Level::HEIGHT;
    for (int i = 0; i < Level::LENGTH; i++) off[i] = 0;
    volume = 0;
    for (int y = 1; y < H - 1; y++)
        for (int pos = y * W + 1; pos < y * W + W - 1; pos++) {
            if (!open[pos]) continue;
            int count = 1, sum = cur[pos];
            if (open[pos - 1])     { sum += cur[pos - 1];     count++; }
            if (open[pos + 1])     { sum += cur[pos + 1];     count++; }
            if (open[pos - W])     { sum += cur[pos - W];     count++; }
            if (open[pos + W])     { sum += cur[pos + W];     count++; }
            int v = sum >= count ? (sum / count) - 1 : 0;
            off[pos] = v;
            volume += v;
        }
    for (int i = 0; i < Level::LENGTH; i++) cur[i] = off[i];
    Q_UNUSED(L);
}

// once per turn: the blobs spread and hurt, burning things take damage
void GameView::cloudsTurn()
{
    static bool open[Level::LENGTH];
    bool any = false;
    for (int b = 0; b < BLOB_COUNT; b++) if (blobVol[b] > 0) any = true;
    if (any) {
        for (int i = 0; i < Level::LENGTH; i++)
            open[i] = (Terrain::flags[level->map[i]] & Terrain::SOLID) == 0;

        // gas
        static const int GAS[3] = { CLOUD_TOXIC, CLOUD_PARALYTIC, CLOUD_CONFUSION };
        for (int g = 0; g < 3; g++) {
            int t = GAS[g];
            if (blobVol[t] <= 0) continue;
            spreadGas(level, blob[t], blobVol[t], open);
        }
        // toxic and paralytic gas cancel each other out
        if (blobVol[CLOUD_TOXIC] > 0 && blobVol[CLOUD_PARALYTIC] > 0)
            for (int i = 0; i < Level::LENGTH; i++) {
                int tx = blob[CLOUD_TOXIC][i], pa = blob[CLOUD_PARALYTIC][i];
                if (tx <= 0 || pa <= 0) continue;
                if (pa >= tx) { blobVol[CLOUD_TOXIC] -= tx; blob[CLOUD_TOXIC][i] = 0; }
                else          { blobVol[CLOUD_PARALYTIC] -= pa; blob[CLOUD_PARALYTIC][i] = 0; }
            }

        // fire: lit cells burn out and spread to flammable neighbours (Fire.evolve)
        if (blobVol[CLOUD_FLAME] > 0) {
            int* cur = blob[CLOUD_FLAME];
            static int nxt[Level::LENGTH];
            const int W = Level::WIDTH;
            for (int i = 0; i < Level::LENGTH; i++) nxt[i] = 0;
            QList<int> burned, lit;
            for (int pos = W + 1; pos < Level::LENGTH - W - 1; pos++) {
                int fire;
                if (cur[pos] > 0) {
                    lit << pos;
                    fire = cur[pos] - 1;
                    if (fire <= 0 && flamableAt(level, pos))
                        burned << pos;
                } else if (flamableAt(level, pos) && (cur[pos - 1] > 0 || cur[pos + 1] > 0 || cur[pos - W] > 0 || cur[pos + W] > 0)) {
                    fire = 4;
                    lit << pos;
                } else {
                    fire = 0;
                }
                nxt[pos] = fire;
            }
            blobVol[CLOUD_FLAME] = 0;
            for (int i = 0; i < Level::LENGTH; i++) { cur[i] = nxt[i]; blobVol[CLOUD_FLAME] += nxt[i]; }
            for (int k = 0; k < lit.size(); k++)
                burnCell(lit[k]);
            for (int k = 0; k < burned.size(); k++)
                setCell(burned[k], Terrain::EMBERS);      // the tile burns down to embers
            if (!burned.isEmpty()) {
                fovDirty = true;
                level->buildFlagMaps();
            }
        }

        // what the gas does to those inside it
        int levelDamage = 5 + depth * 5;
        for (int pass = 0; pass < 2; pass++) {
            for (int g = 0; g < 3; g++) {
                int t = GAS[g];
                if (blobVol[t] <= 0) continue;
                if (pass == 0) {
                    int c = hero.cell();
                    if (!dead && blob[t][c] > 0) {
                        if (t == CLOUD_PARALYTIC) {
                            if (heroParalyzeT <= 0) showMessage(QString::fromUtf8("สูดแก๊สอัมพาต!"));
                            heroParalyzeT = qMax(heroParalyzeT, 20);
                        } else if (t == CLOUD_CONFUSION) {
                            confuseT = qMax(confuseT, 4);
                        } else {
                            int dmg = (heroHT + levelDamage) / 40;
                            if (Random::Int(40) < (heroHT + levelDamage) % 40) dmg++;
                            damageHero(dmg, KILL_GAS);
                        }
                    }
                } else {
                    QVector<Mob>& v = mobs();
                    for (int i = 0; i < v.size(); i++) {
                        Mob& m = v[i];
                        if (!m.alive || blob[t][m.pos] <= 0 || m.type == MOB_DM300) continue;
                        if (t == CLOUD_PARALYTIC) {
                            m.paralyzeT = qMax(m.paralyzeT, 20);
                        } else if (t == CLOUD_CONFUSION) {
                            m.confuseT = qMax(m.confuseT, 4);
                        } else {
                            int dmg = (m.HT + levelDamage) / 40;
                            if (Random::Int(40) < (m.HT + levelDamage) % 40) dmg++;
                            damageMob(m, dmg);
                        }
                    }
                }
                if (dead) return;
            }
        }
    }
    burningTurn();
}

// Burning.act: 1-4 damage a turn, scrolls in the pack burn, the fire goes out
// in water or at random
void GameView::burningTurn()
{
    if (burnT > 0 && !dead) {
        damageHero(Random::IntRange(1, 4), KILL_FIRE);
        if (dead) return;
        if (!bag.isEmpty()) {
            int k = Random::Int(bag.size());
            if (isScroll(bag[k].kind)) {
                showMessage(QString::fromUtf8("%1ไหม้เป็นเถ้า!").arg(QString::fromUtf8(itemInfo(bag[k].kind).name)));
                if (--bag[k].quantity <= 0) bag.removeAt(k);
                playSound(SND_BURN, 60);
            }
        }
        if (flamableAt(level, hero.cell()))
            seedBlob(CLOUD_FLAME, hero.cell(), 4);
        burnT--;
        if (burnT <= 0 || Random::Float() > (2.0f + (float)heroHP / heroHT) / 3.0f || level->water[hero.cell()]) {
            burnT = 0;
            showMessage(QString::fromUtf8("ไฟดับแล้ว"));
        }
    }
    QVector<Mob>& v = mobs();
    for (int i = 0; i < v.size(); i++) {
        Mob& m = v[i];
        if (!m.alive || m.burnT <= 0) continue;
        damageMob(m, Random::IntRange(1, 4));
        if (!m.alive) continue;
        if (flamableAt(level, m.pos))
            seedBlob(CLOUD_FLAME, m.pos, 4);
        m.burnT--;
        if (m.burnT <= 0 || Random::Float() > (2.0f + (float)m.HP / m.HT) / 3.0f ||
            (level->water[m.pos] && !mobInfo(m.type).flying))
            m.burnT = 0;
    }
}

static float hashF(int cell, int i, int salt)
{
    quint32 h = (quint32)cell * 2654435761u + (quint32)i * 40503u + (quint32)salt * 97u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return (h & 0xFFFF) / 65535.0f;
}

// a little flame that rises and shrinks: FlameParticle
void GameView::drawFlames(QPainter& p, int x, int y)
{
    float t = clock.elapsed() / 1000.0f;
    for (int i = 0; i < 4; i++) {
        float ph = t / 0.55f + hashF(x * 7 + y, i, 1);
        ph -= (int)ph;
        int sz = (int)((6.0f - 4.0f * ph) * SCALE / 2) + 2;
        int px = x + (int)(hashF(x + y * 5, i, 2) * (TILE - sz));
        int py = y + TILE - sz - (int)(ph * (TILE - 4));
        QColor c(255, 230 - (int)(150 * ph), 40, 255 - (int)(190 * ph));
        p.fillRect(px, py, sz, sz, c);
    }
}

void GameView::drawClouds(QPainter& p, int cx0, int cy0)
{
    int now = clock.elapsed();
    float t = now / 1000.0f;
    p.setPen(Qt::NoPen);
    static const QColor GC[3] = { QColor(80, 200, 70), QColor(240, 220, 80), QColor(205, 110, 235) };
    static const int GT[3] = { CLOUD_TOXIC, CLOUD_PARALYTIC, CLOUD_CONFUSION };
    for (int cell = 0; cell < Level::LENGTH; cell++) {
        if (!fov[cell]) continue;
        int x = (cell % Level::WIDTH) * TILE - cx0, y = (cell / Level::WIDTH) * TILE - cy0;
        if (x < -TILE || y < -TILE || x > width() || y > height()) continue;
        for (int g = 0; g < 3; g++) {
            int v = blob[GT[g]][cell];
            if (v <= 0) continue;
            int n = v > 40 ? 3 : v > 6 ? 2 : 1;
            for (int i = 0; i < n; i++) {           // Speck puffs that swell and fade
                float ph = t / 1.5f + hashF(cell, i, g);
                ph -= (int)ph;
                int sz = 8 + (int)(ph * 14);
                int px = x + (int)(hashF(cell, i, 5) * (TILE - 8)) - sz / 4;
                int py = y + (int)(hashF(cell, i, 6) * (TILE - 8)) - (int)(ph * 10);
                QColor c = GC[g];
                c.setAlpha((int)((v > 20 ? 170 : 70 + v * 5) * (1.0f - ph)));
                p.fillRect(px, py, sz, sz, c);
            }
        }
        if (blob[CLOUD_FLAME][cell] > 0)
            drawFlames(p, x, y);
    }
    // burning creatures carry flames
    if (burnT > 0)
        drawFlames(p, hero.x * TILE - cx0, hero.y * TILE - cy0);
    const QVector<Mob>& mv = mobs();
    for (int i = 0; i < mv.size(); i++)
        if (mv[i].alive && mv[i].burnT > 0 && fov[mv[i].pos])
            drawFlames(p, (mv[i].pos % Level::WIDTH) * TILE - cx0, (mv[i].pos / Level::WIDTH) * TILE - cy0);

    // splashes of a broken flask
    for (int i = splashes.size() - 1; i >= 0; i--) {
        float age = (now - splashes[i].ms) / 1000.0f;
        if (age > 0.6f) { splashes.removeAt(i); continue; }
        int sx = (splashes[i].cell % Level::WIDTH) * TILE + TILE / 2 - cx0;
        int sy = (splashes[i].cell / Level::WIDTH) * TILE + TILE / 2 - cy0;
        for (int k = 0; k < 10; k++) {
            float ang = (k + hashF(splashes[i].cell, k, 9) * 0.8f) * 0.628f;
            float sp = (50.0f + 60.0f * hashF(splashes[i].cell, k, 3)) * SCALE / 2;
            int dx = (int)(__builtin_cosf(ang) * sp * age);
            int dy = (int)(__builtin_sinf(ang) * sp * age * 0.6f - 60.0f * age * SCALE / 2 + 220.0f * age * age * SCALE / 2);
            QColor c = splashes[i].c;
            c.setAlpha((int)(255 * (1.0f - age / 0.6f)));
            p.fillRect(sx + dx, sy + dy, 4, 4, c);
        }
    }
    // the flask in flight
    if (pendThrow && pendT > 0.0f) {
        float u = 1.0f - pendT / 0.32f;
        if (u < 0.0f) u = 0.0f;
        int ax = (hero.cell() % Level::WIDTH) * TILE - cx0, ay = (hero.cell() / Level::WIDTH) * TILE - cy0;
        int bx = (pendLand % Level::WIDTH) * TILE - cx0, by = (pendLand / Level::WIDTH) * TILE - cy0;
        int fx = ax + (int)((bx - ax) * u), fy = ay + (int)((by - ay) * u) - (int)(__builtin_sinf(u * 3.14159f) * 22);
        itemSheet.draw(p, fx + (TILE - 16 * SCALE) / 2, fy + (TILE - 16 * SCALE) / 2, itemImage(Item(pendKind)), false);
    }
}

// hero buffs run down with time
void GameView::buffsTurn(float time)
{
    int t = (int)(time + 0.5f);
    if (t < 1) t = 1;
    if (levitateT > 0) {
        levitateT -= t;
        if (levitateT <= 0) {
            levitateT = 0;
            if (level->pit[hero.cell()]) {
                // falling down the chasm to the next floor
                showMessage(QString::fromUtf8("ร่วงลงเหว!"));
                int dmg = Random::IntRange(heroHT / 8, heroHT / 4);
                enterLevel(depth + 1, true);
                damageHero(dmg, KILL_FALL);
                return;
            }
            showMessage(QString::fromUtf8("เท้าแตะพื้นอีกครั้ง"));
        }
    }
    if (godT > 0) {
        godT -= t;
        if (godT <= 0) { godT = 0; showMessage(QString::fromUtf8("พลังเทพจางหาย")); }
    }
    if (mindT > 0) mindT -= t;
    if (mindT < 0) mindT = 0;
    if (invisT > 0) {
        invisT -= t;
        if (invisT <= 0) { invisT = 0; showMessage(QString::fromUtf8("ร่างกายกลับมามองเห็นได้")); }
    }
}

// ------------------------------------------------------------------ throwing

// Ballistica: fly along a straight line, stop at a creature or before a wall
int GameView::throwLanding(int target)
{
    int x0 = hero.x, y0 = hero.y;
    int x1 = target % Level::WIDTH, y1 = target / Level::WIDTH;
    int dx = qAbs(x1 - x0), dy = qAbs(y1 - y0);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    int last = hero.cell();
    int x = x0, y = y0;
    while (x != x1 || y != y1) {
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x += sx; }
        if (e2 < dx) { err += dx; y += sy; }
        int c = x + y * Level::WIDTH;
        if (!level->passable[c] && level->losBlocking[c])
            return last;
        last = c;
        if (mobAt(c))
            return c;
    }
    return last;
}

// ------------------------------------------------------------------ scrolls

void GameView::teleportHero()
{
    playSound(SND_TELEPORT);
    for (int tries = 0; tries < 300; tries++) {
        int c = Random::Int(Level::LENGTH);
        if (!level->passable[c] || level->avoid[c] || level->pit[c] || mobAt(c) || c == hero.cell())
            continue;
        hero.place(c);
        targetCell = -1;
        exploring = false;
        updateFov();
        followHero(0.0f, true);
        showMessage(QString::fromUtf8("วาร์ป! ไปโผล่อีกที่หนึ่งของชั้นนี้"));
        return;
    }
    showMessage(QString::fromUtf8("รู้สึกเวียนหัวแปลก ๆ แต่ไม่มีอะไรเกิดขึ้น"));
}

// ScrollOfMagicMapping: every cell that is not deep inside rock, secrets found
void GameView::magicMapping()
{
    for (int c = 0; c < Level::LENGTH; c++) {
        bool show = level->passable[c] || level->secret[c];
        int x = c % Level::WIDTH;
        for (int dy = -1; dy <= 1 && !show; dy++)
            for (int dx = -1; dx <= 1 && !show; dx++) {
                int nx = x + dx, n = c + dx + dy * Level::WIDTH;
                if (nx >= 0 && nx < Level::WIDTH && n >= 0 && n < Level::LENGTH
                    && (level->passable[n] || level->secret[n]))
                    show = true;
            }
        if (show)
            level->mapped[c] = true;
        if (level->secret[c])
            setCell(c, Terrain::discover(level->map[c]));
    }
    rebuildTerrainCache();
    rebuildFog();
    showMessage(QString::fromUtf8("แผนที่ทั้งชั้นปรากฏในหัว"));
}

void GameView::readScroll(int kind)
{
    playSound(SND_READ);
    QVector<Mob>& v = mobs();
    switch (kind) {
    case IK_SCROLL_TELEPORT:
        teleportHero();
        break;
    case IK_SCROLL_REMOVECURSE: {
        int n = 0;
        if (weapon.cursed) { weapon.cursed = false; n++; }
        if (armor.cursed) { armor.cursed = false; n++; }
        for (int i = 0; i < bag.size(); i++)
            if (bag[i].cursed) { bag[i].cursed = false; n++; }
        showMessage(n ? QString::fromUtf8("คำสาป %1 ชิ้นสลายไป").arg(n)
                      : QString::fromUtf8("รู้สึกเหมือนมีใครคอยปกป้อง"));
        break;
    }
    case IK_SCROLL_MAPPING:
        magicMapping();
        break;
    case IK_SCROLL_CHALLENGE:
        for (int i = 0; i < v.size(); i++)
            if (v[i].alive) {
                v[i].state = MS_HUNTING;
                v[i].target = hero.cell();
                v[i].enemySeen = true;
            }
        showMessage(QString::fromUtf8("เสียงท้าทายดังก้องไปทั้งชั้น!"));
        break;
    case IK_SCROLL_TERROR: {
        int n = 0;
        for (int i = 0; i < v.size(); i++)
            if (v[i].alive && fov[v[i].pos]) {
                v[i].terrorT = 10;
                v[i].state = MS_HUNTING;
                n++;
            }
        showMessage(n ? QString::fromUtf8("แสงแดงจ้า! มอนสเตอร์ %1 ตัววิ่งหนี").arg(n)
                      : QString::fromUtf8("แสงแดงจ้าวาบขึ้น"));
        break;
    }
    case IK_SCROLL_LULLABY: {
        int n = 0;
        for (int i = 0; i < v.size(); i++)
            if (v[i].alive && fov[v[i].pos]) {
                v[i].state = MS_SLEEPING;
                v[i].enemySeen = false;
                n++;
            }
        showMessage(n ? QString::fromUtf8("เสียงเพลงกล่อม มอนสเตอร์ %1 ตัวหลับไป").arg(n)
                      : QString::fromUtf8("เสียงเพลงกล่อมแผ่วเบา"));
        break;
    }
    case IK_SCROLL_PSIONIC: {
        int n = 0;
        for (int i = 0; i < v.size(); i++)
            if (v[i].alive && fov[v[i].pos]) {
                damageMob(v[i], v[i].HT);
                n++;
            }
        showMessage(QString::fromUtf8("คลื่นจิตระเบิดออกมา! (%1 ตัว)").arg(n));
        damageHero(Random::IntRange(heroHT / 3, heroHT / 2), KILL_PSIONIC);
        break;
    }
    default:
        showMessage(QString::fromUtf8("ตัวอักษรเลือนหายไป ไม่มีอะไรเกิดขึ้น"));
        break;
    }
}

// identify / upgrade: the item the player picked in the backpack
void GameView::applyToSelected(int slot)
{
    Item* it = slotItem(slot);
    if (!it || !(isWeapon(it->kind) || isArmor(it->kind))) {
        showMessage(QString::fromUtf8("เลือกอาวุธหรือเกราะ"));
        return;
    }
    int kind = invMode;
    invMode = 0;
    // use up the scroll
    for (int i = 0; i < bag.size(); i++)
        if (bag[i].kind == kind) {
            if (--bag[i].quantity <= 0) {
                bag.removeAt(i);
                if (slot >= 0 && i < slot)
                    slot--;                // the picked item moved one slot left
            }
            break;
        }
    it = slotItem(slot);
    if (!it)
        return;
    if (kind == IK_SCROLL_IDENTIFY) {
        it->known = true;
        showMessage(QString::fromUtf8("ตรวจสอบแล้ว: ") + itemName(*it)
                    + (it->cursed ? QString::fromUtf8(" · ต้องคำสาป!") : QString()));
    } else {                               // upgrade
        it->level++;
        it->cursed = false;
        showMessage(QString::fromUtf8("อัปเกรดแล้ว: ") + itemName(*it));
        addFloat(hero.cell(), QString("+1"), QColor(120, 200, 255));
    }
    invSel = slot;
    closeInventory();
    heroSpend(1.0f);
}

// ------------------------------------------------------------------ overlays

// drawn above the fog: monsters sensed by mind vision, buff list, aim hint
void GameView::drawEffectsOverlay(QPainter& p, int cx0, int cy0)
{
    if (mindT > 0) {
        QVector<Mob>& v = mobs();
        p.setOpacity(0.65);
        for (int i = 0; i < v.size(); i++) {
            const Mob& m = v[i];
            if (!m.alive || fov[m.pos])
                continue;
            const Sheet& sh = mobSheets[m.type];
            int x = m.pos % Level::WIDTH, y = m.pos / Level::WIDTH;
            int px = (int)((x + 0.5f) * TILE - sh.frameW() * 0.5f) - cx0;
            int py = (int)((y + 1.0f) * TILE - sh.frameH()) - cy0;
            sh.draw(p, px, py, m.anim.frame(), m.flip);
        }
        p.setOpacity(1.0);
    }
    QStringList b;
    if (levitateT > 0) b << QString::fromUtf8("ลอย %1").arg(levitateT);
    if (mindT > 0) b << QString::fromUtf8("จิตทิพย์ %1").arg(mindT);
    if (invisT > 0) b << QString::fromUtf8("ล่องหน %1").arg(invisT);
    if (heroParalyzeT > 0) b << QString::fromUtf8("อัมพาต");
    if (hunger >= 360.0f) b << QString::fromUtf8("อดอยาก!");
    else if (hunger >= 260.0f) b << QString::fromUtf8("หิว");
    if (poisonT > 0) b << QString::fromUtf8("พิษ %1").arg(poisonT);
    if (rootT > 0) b << QString::fromUtf8("ขาชา %1").arg(rootT);
    if (slowT > 0) b << QString::fromUtf8("ช้า %1").arg(slowT);
    if (confuseT > 0) b << QString::fromUtf8("มึนงง %1").arg(confuseT);
    if (earthPos >= 0 && earthArmor > 0) b << QString::fromUtf8("เกราะราก %1").arg(earthArmor);
    if (sunPos >= 0) b << QString::fromUtf8("ตะวัน");
    if (!b.isEmpty())
        drawCachedText(p, 22, QRect(6, 50, width() - 12, 20), b.join(QString::fromUtf8(" · ")),
                       QColor(160, 220, 255), 14, true, Qt::AlignLeft | Qt::AlignVCenter);
}

// ------------------------------------------------------------------ traps
// Level.press for traps. A trap goes quiet after it fires (becomes an inactive trap).

bool GameView::isTrapTile(int t)
{
    switch (t) {
    case Terrain::TOXIC_TRAP: case Terrain::FIRE_TRAP: case Terrain::PARALYTIC_TRAP: case Terrain::POISON_TRAP:
    case Terrain::ALARM_TRAP: case Terrain::LIGHTNING_TRAP: case Terrain::GRIPPING_TRAP: case Terrain::SUMMONING_TRAP:
    case Terrain::SECRET_TOXIC_TRAP: case Terrain::SECRET_FIRE_TRAP: case Terrain::SECRET_PARALYTIC_TRAP:
    case Terrain::SECRET_POISON_TRAP: case Terrain::SECRET_ALARM_TRAP: case Terrain::SECRET_LIGHTNING_TRAP:
    case Terrain::SECRET_GRIPPING_TRAP: case Terrain::SECRET_SUMMONING_TRAP:
        return true;
    }
    return false;
}

void GameView::trapPress(int cell)
{
    int t = level->map[cell];
    if (!isTrapTile(t) || levitateT > 0)
        return;
    int kind = Terrain::discover(t);            // the revealed form of a secret trap
    if (kind == 0) kind = t;
    setCell(cell, Terrain::INACTIVE_TRAP);
    level->visited[cell] = true;
    level->buildFlagMaps();
    rebuildTerrainCache();
    switch (kind) {
    case Terrain::TOXIC_TRAP:
        showMessage(QString::fromUtf8("กับดัก! แก๊สพิษพุ่งออกมา"));
        seedBlob(CLOUD_TOXIC, cell, 300 + 20 * depth);
        break;
    case Terrain::FIRE_TRAP:
        showMessage(QString::fromUtf8("กับดัก! เปลวไฟระเบิด"));
        seedBlob(CLOUD_FLAME, cell, 2);
        igniteHero();
        break;
    case Terrain::PARALYTIC_TRAP:
        showMessage(QString::fromUtf8("กับดัก! แก๊สอัมพาตฟุ้ง"));
        seedBlob(CLOUD_PARALYTIC, cell, 80 + 5 * depth);
        break;
    case Terrain::POISON_TRAP:
        showMessage(QString::fromUtf8("กับดัก! ลูกดอกอาบยาพิษ"));
        poisonT += 4 + depth / 2;
        break;
    case Terrain::ALARM_TRAP: {
        showMessage(QString::fromUtf8("กับดัก! เสียงเตือนดังสนั่น"));
        playSound(SND_ALERT);
        QVector<Mob>& v = mobs();
        for (int i = 0; i < v.size(); i++)
            if (v[i].alive && !(mobInfo(v[i].type).flags & MF_BOSS)) {
                v[i].state = MS_HUNTING;
                v[i].target = cell;
                v[i].alertT = 0.8f;
            }
        break;
    }
    case Terrain::LIGHTNING_TRAP: {
        int dmg = Random::IntRange(1 + depth / 2, 5 + depth);
        showMessage(QString::fromUtf8("กับดัก! ฟ้าผ่า %1").arg(dmg));
        playSound(SND_LIGHTNING);
        damageHero(dmg, -1);
        break;
    }
    case Terrain::GRIPPING_TRAP:
        showMessage(QString::fromUtf8("กับดัก! หนามเกี่ยวขาไว้"));
        damageHero(Random::IntRange(1, 2 + depth / 3), -1);
        if (!dead) rootT = qMax(rootT, 3);
        break;
    case Terrain::SUMMONING_TRAP: {
        showMessage(QString::fromUtf8("กับดัก! สัตว์ร้ายถูกเรียกมา"));
        QVector<Mob>& v = mobs();
        int n = 2 + depth / 8;
        for (int k = 0; k < n; k++) {
            int c = freeCellNear(cell, 1, 3);
            if (c < 0) break;
            Mob m;
            m.id = nextMobId++;
            m.type = randomMobType(depth);
            m.pos = m.fromPos = c;
            m.HT = m.HP = mobInfo(m.type).HT;
            m.state = MS_HUNTING;
            m.target = cell;
            m.enemySeen = true;
            m.time = gameTime + 1.0f;
            m.anim.play(mobInfo(m.type).idle);
            v.append(m);
        }
        break;
    }
    }
    interruptHero();
    fovDirty = true;
}
