// level.cpp - floor generation, ported from Pixel Dungeon (watabou, GPLv3):
// Level.java, RegularLevel.java, Room.java, SewerLevel.java, Patch.java,
// painters/StandardPainter, EntrancePainter, ExitPainter, TunnelPainter.
// Special rooms, items and mobs come in later milestones.
#include "level.h"
#include "terrain.h"
#include "rng.h"

#include <QtCore/QVector>
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/qmath.h>

using namespace Terrain;

static const int W = Level::WIDTH;
static const int NEIGHBOURS8[8] = { +1, -1, +W, -W, +1 + W, +1 - W, -1 + W, -1 - W };

static bool bossLevel(int depth)
{
    return depth == 5 || depth == 10 || depth == 15 || depth == 20 || depth == 25;
}

// ------------------------------------------------------------------ Rect / Room

struct Rect
{
    int left, top, right, bottom;
    Rect() : left(0), top(0), right(0), bottom(0) {}
    Rect(int l, int t, int r, int b) : left(l), top(t), right(r), bottom(b) {}
    int width() const  { return right - left; }
    int height() const { return bottom - top; }
    int square() const { return width() * height(); }
    Rect intersect(const Rect& o) const
    {
        return Rect(qMax(left, o.left), qMax(top, o.top), qMin(right, o.right), qMin(bottom, o.bottom));
    }
};

struct Door
{
    enum Type { EMPTY, TUNNEL, REGULAR, UNLOCKED, HIDDEN, BARRICADE, LOCKED };
    int x, y, type;
    Door() : x(0), y(0), type(EMPTY) {}
    Door(int x_, int y_) : x(x_), y(y_), type(EMPTY) {}
    void set(int t) { if (t > type) type = t; }
};

enum RoomType { R_NULL, R_STANDARD, R_ENTRANCE, R_EXIT, R_TUNNEL, R_VAULT, R_SHOP, R_BOSSEXIT };

struct Room : public Rect
{
    int type;
    QList<int> neigh;          // neighbour room indexes
    QMap<int, int> conn;       // connected room -> door index (-1 = not placed yet)
    int distance, price;
    int vault;                 // R_VAULT: index into VAULTS[]

    Room() : type(R_NULL), distance(0), price(1), vault(-1) {}
    explicit Room(const Rect& r) : Rect(r), type(R_NULL), distance(0), price(1), vault(-1) {}

    int random(int m = 0) const
    {
        int x = Random::Int(left + 1 + m, right - m);
        int y = Random::Int(top + 1 + m, bottom - m);
        return x + y * W;
    }
    void center(int& cx, int& cy) const
    {
        cx = (left + right) / 2 + (((right - left) & 1) == 1 ? Random::Int(2) : 0);
        cy = (top + bottom) / 2 + (((bottom - top) & 1) == 1 ? Random::Int(2) : 0);
    }
};

// ------------------------------------------------------------------ vaults
// Hand-made room layouts (idea from Dungeon Crawl Stone Soup's vaults).
// A vault is drawn in the middle of a standard room. If its outer edge has a
// wall or statue it needs a ring of floor around it (room inside >= w+2, h+2),
// so every door of the room stays connected. A vault whose edge is all
// walkable can fill the whole inside of the room.
//   .  floor        _  special floor   #  wall        S  statue
//   ~  water        "  high grass      ,  grass       B  bookshelf
//   P  pedestal     O  empty well      E  embers      H  hidden door
// ---- TEST: set to false for the normal game (35% floor 1, 60% deeper)
bool Level::testVaults = false;

struct Vault
{
    const char* name;
    int w, h;
    const char* rows[5];
};

static const Vault VAULTS[] = {
    { "shrine",      5, 5, { "_____", "_S_S_", "__P__", "_S_S_", "_____" } },
    { "small shrine",3, 3, { "S_S", "_P_", "S_S", 0, 0 } },
    { "library",     4, 4, { "####", "#BP#", "#__#", "#H##", 0 } },
    { "fountain",    5, 5, { ".~~~.", "~~_~~", "~_O_~", "~~_~~", ".~~~." } },
    { "pool",        3, 3, { "~~~", "~O~", "~~~", 0, 0 } },
    { "colonnade",   5, 5, { ".....", ".S.S.", ".....", ".S.S.", "....." } },
    { "garden",      3, 3, { "\"\"\"", "\"S\"", "\"\"\"", 0, 0 } },
    { "cross",       5, 5, { "..#..", "..#..", "##_##", "..#..", "..#.." } },
    { "treasury",    4, 4, { "####", "H_P#", "#E_#", "####", 0 } },
    { "pillars",     4, 4, { "S..S", "....", "....", "S..S", 0 } },
    { "embers",      4, 4, { "E__E", "_EE_", "_EE_", "E__E", 0 } },
};
static const int N_VAULTS = sizeof(VAULTS) / sizeof(VAULTS[0]);

QString Level::vaultName(int v)
{
    static const char* TH[] = { "ศาลเจ้า", "ศาลเจ้าเล็ก", "ห้องสมุด", "ห้องน้ำพุ", "สระน้ำ",
                                "ระเบียงเสา", "สวน", "ห้องกากบาท", "ห้องสมบัติ", "ห้องเสาเรียง", "ห้องถ่านไฟ" };
    if (v < 0 || v >= (int)(sizeof(TH) / sizeof(TH[0])))
        return QString::fromUtf8("ห้องพิเศษ");
    return QString::fromUtf8(TH[v]);
}

static int vaultTile(char ch)
{
    switch (ch) {
    case '#': return WALL;
    case 'S': return STATUE;
    case '~': return WATER;
    case '"': return HIGH_GRASS;
    case ',': return GRASS;
    case 'B': return BOOKSHELF;
    case 'P': return PEDESTAL;
    case 'O': return EMPTY_WELL;
    case 'E': return EMBERS;
    case 'H': return SECRET_DOOR;
    case '_': return EMPTY_SP;
    default:  return EMPTY;
    }
}

// true when every cell on the vault's outer edge can be walked on
static bool vaultEdgeOpen(int v)
{
    const Vault& t = VAULTS[v];
    for (int j = 0; j < t.h; j++)
        for (int i = 0; i < t.w; i++)
            if (i == 0 || j == 0 || i == t.w - 1 || j == t.h - 1)
                if (!(Terrain::flags[vaultTile(t.rows[j][i])] & PASSABLE))
                    return false;
    return true;
}

static bool vaultFits(const Room& r, int v)
{
    int ring = vaultEdgeOpen(v) ? 0 : 2;
    return r.width() - 1 >= VAULTS[v].w + ring && r.height() - 1 >= VAULTS[v].h + ring;
}

// ------------------------------------------------------------------ builder

class Builder
{
public:
    Builder(Level& l) : L(l), roomEntrance(-1), roomExit(-1) {}
    bool build();
    void decorate();

private:
    Level& L;
    QVector<Room> rooms;
    QVector<Door> doors;
    int roomEntrance, roomExit;

    static const int minRoomSize = 7;
    static const int maxRoomSize = 9;

    void split(const Rect& r);
    void addNeighbour(int a, int b);
    void connect(int a, int b);
    void buildDistanceMap(int focus);
    QList<int> buildPath(int from, int to);
    void assignRoomType();
    int  randomRoom(int type, int tries);
    void paint();
    void placeDoors(int r);
    void paintDoors(int r);
    bool joinRooms(int r, int n);
    void paintWater();
    void paintGrass();
    void placeTraps();

    // painters
    void set(int x, int y, int v) { if (Level::inside(x, y)) L.map[x + y * W] = v; }
    void set(int cell, int v) { if (cell >= 0 && cell < Level::LENGTH) L.map[cell] = v; }
    void fill(int x, int y, int w, int h, int v);
    void fill(const Rect& r, int v) { fill(r.left, r.top, r.width() + 1, r.height() + 1, v); }
    void fill(const Rect& r, int m, int v) { fill(r.left + m, r.top + m, r.width() + 1 - m * 2, r.height() + 1 - m * 2, v); }
    void drawInside(const Room& room, int fx, int fy, int n, int v);
    QList<int> roomDoors(const Room& r) const;

    void paintRoom(int r);
    void paintStandard(Room& r);
    void paintEntrance(Room& r, bool isExit);
    void paintTunnel(Room& r);
    void paintBurned(Room& r);
    void paintGraveyard(Room& r);
    void paintStriped(Room& r);
    void paintStudy(Room& r);
    void paintBridge(Room& r);
    void paintFissure(Room& r);
    void paintVault(Room& r);
    void paintShop(Room& r);
    void paintBossExit(Room& r);
    bool buildBossChain(int kind);
    int  anteroom;
    void pickShop();
    void pickVault();
};

// Patch.generate: cellular automaton blobs
static void patch(bool* out, float seed, int nGen)
{
    bool a[Level::LENGTH], b[Level::LENGTH];
    bool* off = a;
    bool* cur = b;
    for (int i = 0; i < Level::LENGTH; i++) {
        off[i] = Random::Float() < seed;
        cur[i] = false;
    }
    for (int g = 0; g < nGen; g++) {
        for (int y = 1; y < Level::HEIGHT - 1; y++) {
            for (int x = 1; x < W - 1; x++) {
                int pos = x + y * W;
                int count = 0;
                for (int k = 0; k < 8; k++)
                    if (off[pos + NEIGHBOURS8[k]])
                        count++;
                if (!off[pos] && count >= 5)
                    cur[pos] = true;
                else if (off[pos] && count >= 4)
                    cur[pos] = true;
                else
                    cur[pos] = false;
            }
        }
        bool* t = cur; cur = off; off = t;
    }
    for (int i = 0; i < Level::LENGTH; i++)
        out[i] = off[i];
}

void Builder::fill(int x, int y, int w, int h, int v)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            set(i, j, v);
}

void Builder::drawInside(const Room& room, int fx, int fy, int n, int v)
{
    int sx = 0, sy = 0;
    if (fx == room.left) sx = 1;
    else if (fx == room.right) sx = -1;
    else if (fy == room.top) sy = 1;
    else if (fy == room.bottom) sy = -1;
    int px = fx + sx, py = fy + sy;
    for (int i = 0; i < n; i++) {
        if (v != -1)
            set(px, py, v);
        px += sx; py += sy;
    }
}

QList<int> Builder::roomDoors(const Room& r) const
{
    QList<int> out;
    QMap<int, int>::const_iterator it;
    for (it = r.conn.begin(); it != r.conn.end(); ++it)
        if (it.value() >= 0)
            out.append(it.value());
    return out;
}

void Builder::split(const Rect& rect)
{
    int w = rect.width();
    int h = rect.height();

    if (w > maxRoomSize && h < minRoomSize) {
        int vw = Random::Int(rect.left + 3, rect.right - 3);
        split(Rect(rect.left, rect.top, vw, rect.bottom));
        split(Rect(vw, rect.top, rect.right, rect.bottom));
    } else if (h > maxRoomSize && w < minRoomSize) {
        int vh = Random::Int(rect.top + 3, rect.bottom - 3);
        split(Rect(rect.left, rect.top, rect.right, vh));
        split(Rect(rect.left, vh, rect.right, rect.bottom));
    } else if ((rect.square() > 0 && Random::Float() <= (float)(minRoomSize * minRoomSize / rect.square())
                && w <= maxRoomSize && h <= maxRoomSize) || w < minRoomSize || h < minRoomSize) {
        // (integer division on purpose, same as the Java code)
        rooms.append(Room(rect));
    } else {
        if (Random::Float() < (float)(w - 2) / (w + h - 4)) {
            int vw = Random::Int(rect.left + 3, rect.right - 3);
            split(Rect(rect.left, rect.top, vw, rect.bottom));
            split(Rect(vw, rect.top, rect.right, rect.bottom));
        } else {
            int vh = Random::Int(rect.top + 3, rect.bottom - 3);
            split(Rect(rect.left, rect.top, rect.right, vh));
            split(Rect(rect.left, vh, rect.right, rect.bottom));
        }
    }
}

void Builder::addNeighbour(int a, int b)
{
    Rect i = rooms[a].intersect(rooms[b]);
    if ((i.width() == 0 && i.height() >= 3) || (i.height() == 0 && i.width() >= 3)) {
        rooms[a].neigh.append(b);
        rooms[b].neigh.append(a);
    }
}

void Builder::connect(int a, int b)
{
    if (!rooms[a].conn.contains(b)) {
        rooms[a].conn.insert(b, -1);
        rooms[b].conn.insert(a, -1);
    }
}

// Graph.buildDistanceMap
void Builder::buildDistanceMap(int focus)
{
    for (int i = 0; i < rooms.size(); i++)
        rooms[i].distance = 0x7fffffff;
    QList<int> queue;
    rooms[focus].distance = 0;
    queue.append(focus);
    while (!queue.isEmpty()) {
        int n = queue.takeFirst();
        int dist = rooms[n].distance;
        int price = rooms[n].price;
        for (int k = 0; k < rooms[n].neigh.size(); k++) {
            int e = rooms[n].neigh[k];
            if (rooms[e].distance > dist + price) {
                queue.append(e);
                rooms[e].distance = dist + price;
            }
        }
    }
}

// Graph.buildPath (does not include 'from')
QList<int> Builder::buildPath(int from, int to)
{
    QList<int> path;
    int room = from;
    int guard = 0;
    while (room != to) {
        int min = rooms[room].distance;
        int next = -1;
        for (int k = 0; k < rooms[room].neigh.size(); k++) {
            int e = rooms[room].neigh[k];
            if (rooms[e].distance < min) {
                min = rooms[e].distance;
                next = e;
            }
        }
        if (next < 0 || ++guard > 200)
            return QList<int>();
        path.append(next);
        room = next;
    }
    return path;
}

int Builder::randomRoom(int type, int tries)
{
    for (int i = 0; i < tries; i++) {
        int r = Random::Int(rooms.size());
        if (rooms[r].type == type)
            return r;
    }
    return -1;
}

bool Builder::build()
{
    if (L.bossKind() == 1 || L.bossKind() == 2)
        return buildBossChain(L.bossKind());
    rooms.clear();
    doors.clear();
    split(Rect(0, 0, W - 1, Level::HEIGHT - 1));
    if (rooms.size() < 8)
        return false;

    for (int i = 0; i < rooms.size() - 1; i++)
        for (int j = i + 1; j < rooms.size(); j++)
            addNeighbour(i, j);

    int n = rooms.size();
    int distance;
    int retry = 0;
    int minDistance = (int)qSqrt((qreal)n);
    do {
        int guard = 0;
        do {
            roomEntrance = Random::Int(n);
            if (++guard > 1000) return false;
        } while (rooms[roomEntrance].width() < 4 || rooms[roomEntrance].height() < 4);
        guard = 0;
        do {
            roomExit = Random::Int(n);
            if (++guard > 1000) return false;
        } while (roomExit == roomEntrance || rooms[roomExit].width() < 4 || rooms[roomExit].height() < 4);

        buildDistanceMap(roomExit);
        distance = rooms[roomEntrance].distance;
        if (retry++ > 10)
            return false;
    } while (distance < minDistance);

    rooms[roomEntrance].type = R_ENTRANCE;
    rooms[roomExit].type = R_EXIT;

    QVector<bool> connected(n, false);
    int nConnectedNow = 1;
    connected[roomEntrance] = true;

    buildDistanceMap(roomExit);
    QList<int> path = buildPath(roomEntrance, roomExit);
    if (path.isEmpty())
        return false;
    int room = roomEntrance;
    for (int k = 0; k < path.size(); k++) {
        connect(room, path[k]);
        room = path[k];
        if (!connected[room]) { connected[room] = true; nConnectedNow++; }
    }

    // Graph.setPrice( path, entrance distance ): make a second, different path
    for (int k = 0; k < path.size(); k++)
        rooms[path[k]].price = rooms[roomEntrance].distance;

    buildDistanceMap(roomExit);
    path = buildPath(roomEntrance, roomExit);
    room = roomEntrance;
    for (int k = 0; k < path.size(); k++) {
        connect(room, path[k]);
        room = path[k];
        if (!connected[room]) { connected[room] = true; nConnectedNow++; }
    }

    int nConnected = (int)(n * Random::Float(0.5f, 0.7f));
    int guard = 0;
    while (nConnectedNow < nConnected && ++guard < 10000) {
        // random connected room
        int cr;
        do { cr = Random::Int(n); } while (!connected[cr]);
        if (rooms[cr].neigh.isEmpty())
            continue;
        int orr = rooms[cr].neigh[Random::Int(rooms[cr].neigh.size())];
        if (!connected[orr]) {
            connect(cr, orr);
            connected[orr] = true;
            nConnectedNow++;
        }
    }

    assignRoomType();

    paint();
    paintWater();
    paintGrass();
    placeTraps();
    return true;
}

// Without special rooms yet: dead ends sometimes get an extra connection.
void Builder::assignRoomType()
{
    for (int r = 0; r < rooms.size(); r++) {
        if (rooms[r].type == R_NULL && rooms[r].conn.size() == 1) {
            if (Random::Int(2) == 0) {
                QList<int> cand;
                for (int k = 0; k < rooms[r].neigh.size(); k++) {
                    int nb = rooms[r].neigh[k];
                    if (!rooms[r].conn.contains(nb))
                        cand.append(nb);
                }
                if (cand.size() > 1)
                    connect(r, cand[Random::Int(cand.size())]);
            }
        }
    }

    int count = 0;
    for (int r = 0; r < rooms.size(); r++) {
        if (rooms[r].type == R_NULL) {
            int c = rooms[r].conn.size();
            if (c == 0) {
            } else if (Random::Int(c * c) == 0) {
                rooms[r].type = R_STANDARD;
                count++;
            } else {
                rooms[r].type = R_TUNNEL;
            }
        }
    }

    int guard = 0;
    while (count < 4 && ++guard < 1000) {
        int r = randomRoom(R_TUNNEL, 1);
        if (r >= 0) {
            rooms[r].type = R_STANDARD;
            count++;
        }
    }

    pickShop();
    pickVault();
}

// The bazaar: on the floor picked for it, the biggest standard room
// becomes a shop (ShopPainter). Its inside must be at least 3 x 3.
void Builder::pickShop()
{
    if (!L.wantShop)
        return;
    int best = -1, bestArea = 0;
    for (int r = 0; r < rooms.size(); r++) {
        if (rooms[r].type != R_STANDARD)
            continue;
        int w = rooms[r].width() - 1, h = rooms[r].height() - 1;
        if (w < 3 || h < 3)
            continue;
        int area = w * h;
        if (area > bestArea) { bestArea = area; best = r; }
    }
    if (best < 0)
        return;                           // build() is tried again
    rooms[best].type = R_SHOP;
    L.shopLeft = rooms[best].left; L.shopTop = rooms[best].top;
    L.shopRight = rooms[best].right; L.shopBottom = rooms[best].bottom;
}

void Builder::paintShop(Room& room)
{
    fill(room, WALL);
    fill(room, 1, EMPTY_SP);
    QList<int> ds = roomDoors(room);
    for (int k = 0; k < ds.size(); k++)
        doors[ds[k]].set(Door::REGULAR);
    int cx, cy;
    room.center(cx, cy);
    L.shopKeeper = cx + cy * Level::WIDTH;
}

// One standard room per floor may become a hand-made vault
// (35% on floor 1, 60% deeper; never on boss floors).
void Builder::pickVault()
{
    if (bossLevel(L.depth))
        return;
    if (!Level::testVaults && Random::Int(100) >= (L.depth == 1 ? 35 : 60))
        return;
    QList<int> cand;
    for (int r = 0; r < rooms.size(); r++)
        if (rooms[r].type == R_STANDARD)
            cand.append(r);
    while (!cand.isEmpty()) {
        int k = Random::Int(cand.size());
        int r = cand[k];
        cand.removeAt(k);
        // bigger layouts are picked more often (weight = area)
        QList<int> fits;
        for (int v = 0; v < N_VAULTS; v++)
            if (vaultFits(rooms[r], v))
                for (int k = 0; k < VAULTS[v].w * VAULTS[v].h; k++)
                    fits.append(v);
        if (!fits.isEmpty()) {
            rooms[r].type = R_VAULT;
            rooms[r].vault = fits[Random::Int(fits.size())];
            L.vault = rooms[r].vault;
            L.vaultLeft = rooms[r].left; L.vaultTop = rooms[r].top;
            L.vaultRight = rooms[r].right; L.vaultBottom = rooms[r].bottom;
            return;
        }
    }
}

void Builder::paint()
{
    for (int r = 0; r < rooms.size(); r++) {
        if (rooms[r].type != R_NULL) {
            placeDoors(r);
            paintRoom(r);
        } else if (L.feeling == Level::CHASM && Random::Int(2) == 0) {
            fill(rooms[r], WALL);
        }
    }
    for (int r = 0; r < rooms.size(); r++)
        paintDoors(r);
}

void Builder::placeDoors(int r)
{
    QList<int> keys = rooms[r].conn.keys();
    for (int k = 0; k < keys.size(); k++) {
        int n = keys[k];
        if (rooms[r].conn.value(n) < 0) {
            Rect i = rooms[r].intersect(rooms[n]);
            Door d;
            if (i.width() == 0)
                d = Door(i.left, Random::Int(i.top + 1, i.bottom));
            else
                d = Door(Random::Int(i.left + 1, i.right), i.top);
            doors.append(d);
            int idx = doors.size() - 1;
            rooms[r].conn.insert(n, idx);
            rooms[n].conn.insert(r, idx);
        }
    }
}

void Builder::paintDoors(int r)
{
    QList<int> keys = rooms[r].conn.keys();
    for (int k = 0; k < keys.size(); k++) {
        int n = keys[k];
        if (joinRooms(r, n))
            continue;
        int di = rooms[r].conn.value(n);
        if (di < 0)
            continue;
        const Door& d = doors[di];
        int cell = d.x + d.y * W;
        switch (d.type) {
        case Door::EMPTY:
            set(cell, EMPTY);
            break;
        case Door::TUNNEL:
            set(cell, L.tunnelTile());
            break;
        case Door::REGULAR:
            if (L.depth <= 1) {
                set(cell, DOOR);
            } else {
                bool sec = (L.depth < 6 ? Random::Int(12 - L.depth) : Random::Int(6)) == 0;
                set(cell, sec ? SECRET_DOOR : DOOR);
            }
            break;
        case Door::UNLOCKED:
            set(cell, DOOR);
            break;
        case Door::HIDDEN:
            set(cell, SECRET_DOOR);
            break;
        case Door::BARRICADE:
            set(cell, Random::Int(3) == 0 ? BOOKSHELF : BARRICADE);
            break;
        case Door::LOCKED:
            set(cell, LOCKED_DOOR);
            break;
        }
    }
}

bool Builder::joinRooms(int ri, int ni)
{
    const Room& r = rooms[ri];
    const Room& n = rooms[ni];
    if (r.type != R_STANDARD || n.type != R_STANDARD)
        return false;

    Rect w = r.intersect(n);
    if (w.left == w.right) {
        if (w.bottom - w.top < 3) return false;
        if (w.height() == qMax(r.height(), n.height())) return false;
        if (r.width() + n.width() > maxRoomSize) return false;
        w.top += 1;
        w.right++;
        fill(w.left, w.top, 1, w.height(), EMPTY);
    } else {
        if (w.right - w.left < 3) return false;
        if (w.width() == qMax(r.width(), n.width())) return false;
        if (r.height() + n.height() > maxRoomSize) return false;
        w.left += 1;
        w.bottom++;
        fill(w.left, w.top, w.width(), 1, EMPTY);
    }
    return true;
}

void Builder::paintWater()
{
    bool lake[Level::LENGTH];
    patch(lake, L.feeling == Level::WATER ? 0.60f : 0.45f, 5);
    for (int i = 0; i < Level::LENGTH; i++)
        if (L.map[i] == EMPTY && lake[i])
            L.map[i] = WATER;
}

void Builder::paintGrass()
{
    bool grass[Level::LENGTH];
    patch(grass, L.feeling == Level::GRASS ? 0.60f : 0.40f, 4);

    if (L.feeling == Level::GRASS) {
        for (int r = 0; r < rooms.size(); r++) {
            const Room& room = rooms[r];
            if (room.type != R_NULL && room.type != R_TUNNEL) {
                grass[(room.left + 1) + (room.top + 1) * W] = true;
                grass[(room.right - 1) + (room.top + 1) * W] = true;
                grass[(room.left + 1) + (room.bottom - 1) * W] = true;
                grass[(room.right - 1) + (room.bottom - 1) * W] = true;
            }
        }
    }

    for (int i = W + 1; i < Level::LENGTH - W - 1; i++) {
        if (L.map[i] == EMPTY && grass[i]) {
            int count = 1;
            for (int k = 0; k < 8; k++)
                if (grass[i + NEIGHBOURS8[k]])
                    count++;
            L.map[i] = (Random::Float() < count / 12.0f) ? HIGH_GRASS : GRASS;
        }
    }
}

void Builder::placeTraps()
{
    int nTraps = L.depth <= 1 ? 0 : Random::Int(1, rooms.size() + L.depth);
    static const int secretTraps[8] = {
        SECRET_TOXIC_TRAP, SECRET_FIRE_TRAP, SECRET_PARALYTIC_TRAP, SECRET_POISON_TRAP,
        SECRET_ALARM_TRAP, SECRET_LIGHTNING_TRAP, SECRET_GRIPPING_TRAP, SECRET_SUMMONING_TRAP };
    for (int i = 0; i < nTraps; i++) {
        int pos = Random::Int(Level::LENGTH);
        if (L.map[pos] == EMPTY)
            L.map[pos] = secretTraps[Random::Int(8)];
    }
}

// ------------------------------------------------------------------ painters

void Builder::paintRoom(int r)
{
    Room& room = rooms[r];
    switch (room.type) {
    case R_STANDARD: paintStandard(room); break;
    case R_ENTRANCE: paintEntrance(room, false); break;
    case R_EXIT:     paintEntrance(room, true); break;
    case R_BOSSEXIT: paintBossExit(room); break;
    case R_TUNNEL:   paintTunnel(room); break;
    case R_VAULT:    paintVault(room); break;
    case R_SHOP:     paintShop(room); break;
    default: break;
    }
}

void Builder::paintVault(Room& room)
{
    fill(room, WALL);
    fill(room, 1, EMPTY);
    QList<int> ds = roomDoors(room);
    for (int k = 0; k < ds.size(); k++)
        doors[ds[k]].set(Door::REGULAR);

    const Vault& v = VAULTS[room.vault];
    int inW = room.width() - 1, inH = room.height() - 1;
    int x0 = room.left + 1 + (inW - v.w) / 2;
    int y0 = room.top + 1 + (inH - v.h) / 2;
    bool flip = Random::Int(2) == 0;       // mirror left-right for variety
    for (int j = 0; j < v.h; j++)
        for (int i = 0; i < v.w; i++) {
            char ch = v.rows[j][flip ? v.w - 1 - i : i];
            set(x0 + i, y0 + j, vaultTile(ch));
        }
}

void Builder::paintEntrance(Room& room, bool isExit)
{
    fill(room, WALL);
    fill(room, 1, EMPTY);
    QList<int> ds = roomDoors(room);
    for (int k = 0; k < ds.size(); k++)
        doors[ds[k]].set(Door::REGULAR);
    int cell = room.random(1);
    if (isExit) {
        L.exit = cell;
        set(cell, EXIT);
    } else {
        L.entrance = cell;
        set(cell, ENTRANCE);
    }
}


// BossExitPainter: a walled room whose far wall holds the locked exit
void Builder::paintBossExit(Room& room)
{
    fill(room, WALL);
    fill(room, 1, EMPTY);
    QList<int> ds = roomDoors(room);
    for (int k = 0; k < ds.size(); k++)
        doors[ds[k]].set(Door::REGULAR);
    L.exit = room.top * W + (room.left + room.right) / 2;
    set(L.exit, LOCKED_EXIT);
}

// SewerBossLevel / PrisonBossLevel: one chain of rooms from the stairs up to
// the boss room (kind 1 sewer: 6x6 or bigger; kind 2 prison: arena 7x7 or bigger)
bool Builder::buildBossChain(int kind)
{
    rooms.clear();
    doors.clear();
    anteroom = -1;
    split(Rect(0, 0, W - 1, Level::HEIGHT - 1));
    if (rooms.size() < 8)
        return false;
    for (int i = 0; i < rooms.size() - 1; i++)
        for (int j = i + 1; j < rooms.size(); j++)
            addNeighbour(i, j);

    int n = rooms.size();
    int minDistance = (int)qSqrt((qreal)n);
    int minSize = kind == 1 ? 6 : 7;
    int distance, retry = 0;
    do {
        int guard = 0;
        do {
            roomEntrance = Random::Int(n);
            if (++guard > 1000) return false;
        } while (rooms[roomEntrance].width() < 4 || rooms[roomEntrance].height() < 4);
        guard = 0;
        do {
            roomExit = Random::Int(n);
            if (++guard > 1000) return false;
        } while (roomExit == roomEntrance || rooms[roomExit].width() < minSize
                 || rooms[roomExit].height() < minSize || rooms[roomExit].top == 0);
        buildDistanceMap(roomExit);
        if (kind == 2) {
            QList<int> pp = buildPath(roomEntrance, roomExit);
            distance = pp.size();
        } else {
            distance = rooms[roomEntrance].distance;
        }
        if (retry++ > 10)
            return false;
    } while (distance < (kind == 2 ? 3 : minDistance));

    rooms[roomEntrance].type = R_ENTRANCE;
    rooms[roomExit].type = R_BOSSEXIT;

    buildDistanceMap(roomExit);
    QList<int> path = buildPath(roomEntrance, roomExit);
    if (path.isEmpty())
        return false;
    for (int k = 0; k < path.size(); k++)
        rooms[path[k]].price = rooms[roomEntrance].distance;
    buildDistanceMap(roomExit);
    path = buildPath(roomEntrance, roomExit);
    if (path.isEmpty())
        return false;
    if (kind == 2) {
        if (path.size() < 2)
            return false;
        anteroom = path[path.size() - 2];
        rooms[anteroom].type = R_STANDARD;
    }
    int room = roomEntrance;
    for (int k = 0; k < path.size(); k++) {
        connect(room, path[k]);
        room = path[k];
    }
    for (int r = 0; r < rooms.size(); r++)
        if (rooms[r].type == R_NULL && rooms[r].conn.size() > 0)
            rooms[r].type = R_TUNNEL;

    paint();

    // the door into the boss room must not be on its top wall (the exit is there)
    const Room& er = rooms[roomExit];
    QList<int> ek = er.conn.keys();
    if (ek.isEmpty())
        return false;
    int di = er.conn.value(ek[0]);
    if (di < 0 || doors[di].y == er.top)
        return false;

    L.bossLayout = true;
    L.bossL = er.left; L.bossT = er.top; L.bossR = er.right; L.bossB = er.bottom;
    if (kind == 2) {
        L.arenaDoor = doors[di].x + doors[di].y * W;
        set(L.arenaDoor, LOCKED_DOOR);
        fill(er.left + 2, er.top + 2, er.width() - 3, er.height() - 3, INACTIVE_TRAP);
        // the iron key waits in the room before the arena
        const Room& ar = rooms[anteroom];
        for (int t = 0; t < 200; t++) {
            int c = ar.random(1);
            if (L.map[c] == EMPTY) { L.ironKeyCell = c; break; }
        }
        if (L.ironKeyCell < 0)
            return false;
    }
    paintWater();
    paintGrass();
    placeTraps();
    return true;
}

void Builder::paintTunnel(Room& room)
{
    int floor = L.tunnelTile();
    int cx, cy;
    room.center(cx, cy);
    QList<int> ds = roomDoors(room);

    if (room.width() > room.height() || (room.width() == room.height() && Random::Int(2) == 0)) {
        int from = room.right - 1;
        int to = room.left + 1;
        for (int k = 0; k < ds.size(); k++) {
            const Door& d = doors[ds[k]];
            int step = d.y < cy ? +1 : -1;
            if (d.x == room.left) {
                from = room.left + 1;
                for (int i = d.y; i != cy; i += step) set(from, i, floor);
            } else if (d.x == room.right) {
                to = room.right - 1;
                for (int i = d.y; i != cy; i += step) set(to, i, floor);
            } else {
                if (d.x < from) from = d.x;
                if (d.x > to) to = d.x;
                for (int i = d.y + step; i != cy; i += step) set(d.x, i, floor);
            }
        }
        for (int i = from; i <= to; i++) set(i, cy, floor);
    } else {
        int from = room.bottom - 1;
        int to = room.top + 1;
        for (int k = 0; k < ds.size(); k++) {
            const Door& d = doors[ds[k]];
            int step = d.x < cx ? +1 : -1;
            if (d.y == room.top) {
                from = room.top + 1;
                for (int i = d.x; i != cx; i += step) set(i, from, floor);
            } else if (d.y == room.bottom) {
                to = room.bottom - 1;
                for (int i = d.x; i != cx; i += step) set(i, to, floor);
            } else {
                if (d.y < from) from = d.y;
                if (d.y > to) to = d.y;
                for (int i = d.x + step; i != cx; i += step) set(i, d.y, floor);
            }
        }
        for (int i = from; i <= to; i++) set(cx, i, floor);
    }
    for (int k = 0; k < ds.size(); k++)
        doors[ds[k]].set(Door::TUNNEL);
}

void Builder::paintStandard(Room& room)
{
    fill(room, WALL);
    QList<int> ds = roomDoors(room);
    for (int k = 0; k < ds.size(); k++)
        doors[ds[k]].set(Door::REGULAR);

    if (!bossLevel(L.depth) && Random::Int(5) == 0) {
        int c = Random::Int(6);
        // Java switch with fall-through kept as gotos-free ifs
        if (c == 0) {
            if (L.feeling != Level::GRASS) {
                if (qMin(room.width(), room.height()) >= 4 && qMax(room.width(), room.height()) >= 6) {
                    paintGraveyard(room);
                    return;
                }
                c = -1;
            } else {
                c = 1;              // falls through to "burned"
            }
        }
        if (c == 1) {
            if (L.depth > 1) { paintBurned(room); return; }
            c = -1;
        }
        if (c == 2) {
            if (qMax(room.width(), room.height()) >= 4) { paintStriped(room); return; }
            c = -1;
        }
        if (c == 3) {
            if (room.width() >= 6 && room.height() >= 6) { paintStudy(room); return; }
            c = -1;
        }
        if (c == 4) {
            if (L.feeling != Level::WATER) {
                if (room.conn.size() == 2 && room.width() >= 4 && room.height() >= 4) {
                    paintBridge(room);
                    return;
                }
                c = -1;
            } else {
                c = 5;              // falls through to "fissure"
            }
        }
        if (c == 5) {
            if (!bossLevel(L.depth) && !bossLevel(L.depth + 1) && qMin(room.width(), room.height()) >= 5) {
                paintFissure(room);
                return;
            }
        }
    }
    fill(room, 1, EMPTY);
}

void Builder::paintBurned(Room& room)
{
    for (int i = room.top + 1; i < room.bottom; i++) {
        for (int j = room.left + 1; j < room.right; j++) {
            int t = EMBERS;
            switch (Random::Int(5)) {
            case 0: t = EMPTY; break;
            case 1: t = FIRE_TRAP; break;
            case 2: t = SECRET_FIRE_TRAP; break;
            case 3: t = INACTIVE_TRAP; break;
            }
            L.map[i * W + j] = t;
        }
    }
}

// Graveyard: tombs with items come with the item system (M3); grass for now
void Builder::paintGraveyard(Room& room)
{
    fill(room.left + 1, room.top + 1, room.width() - 1, room.height() - 1, GRASS);
}

void Builder::paintStriped(Room& room)
{
    fill(room.left + 1, room.top + 1, room.width() - 1, room.height() - 1, EMPTY_SP);
    if (room.width() > room.height()) {
        for (int i = room.left + 2; i < room.right; i += 2)
            fill(i, room.top + 1, 1, room.height() - 1, HIGH_GRASS);
    } else {
        for (int i = room.top + 2; i < room.bottom; i += 2)
            fill(room.left + 1, i, room.width() - 1, 1, HIGH_GRASS);
    }
}

void Builder::paintStudy(Room& room)
{
    fill(room.left + 1, room.top + 1, room.width() - 1, room.height() - 1, BOOKSHELF);
    fill(room.left + 2, room.top + 2, room.width() - 3, room.height() - 3, EMPTY_SP);
    QList<int> ds = roomDoors(room);
    for (int k = 0; k < ds.size(); k++) {
        const Door& d = doors[ds[k]];
        if (d.x == room.left) set(d.x + 1, d.y, EMPTY);
        else if (d.x == room.right) set(d.x - 1, d.y, EMPTY);
        else if (d.y == room.top) set(d.x, d.y + 1, EMPTY);
        else if (d.y == room.bottom) set(d.x, d.y - 1, EMPTY);
    }
    int cx, cy;
    room.center(cx, cy);
    set(cx, cy, PEDESTAL);
}

void Builder::paintBridge(Room& room)
{
    fill(room.left + 1, room.top + 1, room.width() - 1, room.height() - 1,
         !bossLevel(L.depth) && !bossLevel(L.depth + 1) && Random::Int(3) == 0 ? CHASM : WATER);

    QList<int> ds = roomDoors(room);
    if (ds.size() < 2)
        return;
    const Door d1 = doors[ds[0]];
    const Door d2 = doors[ds[1]];
    int cx, cy;

    if ((d1.x == room.left && d2.x == room.right) || (d1.x == room.right && d2.x == room.left)) {
        int s = room.width() / 2;
        drawInside(room, d1.x, d1.y, s, EMPTY_SP);
        drawInside(room, d2.x, d2.y, s, EMPTY_SP);
        room.center(cx, cy);
        fill(cx, qMin(d1.y, d2.y), 1, qAbs(d1.y - d2.y) + 1, EMPTY_SP);
    } else if ((d1.y == room.top && d2.y == room.bottom) || (d1.y == room.bottom && d2.y == room.top)) {
        int s = room.height() / 2;
        drawInside(room, d1.x, d1.y, s, EMPTY_SP);
        drawInside(room, d2.x, d2.y, s, EMPTY_SP);
        room.center(cx, cy);
        fill(qMin(d1.x, d2.x), cy, qAbs(d1.x - d2.x) + 1, 1, EMPTY_SP);
    } else if (d1.x == d2.x) {
        fill(d1.x == room.left ? room.left + 1 : room.right - 1, qMin(d1.y, d2.y), 1, qAbs(d1.y - d2.y) + 1, EMPTY_SP);
    } else if (d1.y == d2.y) {
        fill(qMin(d1.x, d2.x), d1.y == room.top ? room.top + 1 : room.bottom - 1, qAbs(d1.x - d2.x) + 1, 1, EMPTY_SP);
    } else if (d1.y == room.top || d1.y == room.bottom) {
        drawInside(room, d1.x, d1.y, qAbs(d1.y - d2.y), EMPTY_SP);
        drawInside(room, d2.x, d2.y, qAbs(d1.x - d2.x), EMPTY_SP);
    } else if (d1.x == room.left || d1.x == room.right) {
        drawInside(room, d1.x, d1.y, qAbs(d1.x - d2.x), EMPTY_SP);
        drawInside(room, d2.x, d2.y, qAbs(d1.y - d2.y), EMPTY_SP);
    }
}

void Builder::paintFissure(Room& room)
{
    fill(room.left + 1, room.top + 1, room.width() - 1, room.height() - 1, EMPTY);
    for (int i = room.top + 2; i < room.bottom - 1; i++) {
        for (int j = room.left + 2; j < room.right - 1; j++) {
            int v = qMin(i - room.top, room.bottom - i);
            int h = qMin(j - room.left, room.right - j);
            if (qMin(v, h) > 2 || Random::Int(2) == 0)
                set(j, i, CHASM);
        }
    }
}

// SewerLevel.decorate (used for every region until the others are ported)
void Builder::decorate()
{
    int* map = L.map;
    const int LEN = Level::LENGTH;
    for (int i = 0; i < W; i++)
        if (map[i] == WALL && map[i + W] == WATER && Random::Int(4) == 0)
            map[i] = WALL_DECO;
    for (int i = W; i < LEN - W; i++)
        if (map[i] == WALL && map[i - W] == WALL && map[i + W] == WATER && Random::Int(2) == 0)
            map[i] = WALL_DECO;
    for (int i = W + 1; i < LEN - W - 1; i++) {
        if (map[i] == EMPTY) {
            int count = (map[i + 1] == WALL ? 1 : 0) + (map[i - 1] == WALL ? 1 : 0) +
                        (map[i + W] == WALL ? 1 : 0) + (map[i - W] == WALL ? 1 : 0);
            if (Random::Int(16) < count * count)
                map[i] = EMPTY_DECO;
        }
    }
    if (L.bossKind() == 1 && L.bossLayout) {   // SewerBossLevel.decorate: water under the exit wall
        int start = L.bossT * W + L.bossL + 1;
        int end = start + (L.bossR - L.bossL) - 1;
        for (int i = start; i < end; i++) {
            if (i != L.exit) {
                map[i] = WALL_DECO;
                map[i + W] = WATER;
            } else {
                map[i + W] = EMPTY;
            }
        }
    }
    if (roomEntrance >= 0) {
        for (int guard = 0; guard < 100; guard++) {
            int pos = rooms[roomEntrance].random();
            if (pos != L.entrance) {
                map[pos] = SIGN;
                break;
            }
        }
    }
}

// ------------------------------------------------------------------ Level


// ------------------------------------------------------------------ boss floors with a fixed layout

static void fillR(Level& L, int x, int y, int w, int h, int v)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            if (Level::inside(i, j))
                L.map[i + j * W] = v;
}

// CavesBossLevel: a small walled room in the middle, caves round it
static void buildCavesBoss(Level& L)
{
    const int RL = W / 2 - 2, RR = W / 2 + 2, RT = Level::HEIGHT / 2 - 2, RB = Level::HEIGHT / 2 + 2;
    int topMost = 1000;
    for (int i = 0; i < 8; i++) {
        int left, right, top, bottom;
        if (Random::Int(2) == 0) { left = Random::Int(1, RL - 3); right = RR + 3; }
        else                     { left = RL - 3; right = Random::Int(RR + 3, W - 1); }
        if (Random::Int(2) == 0) { top = Random::Int(2, RT - 3); bottom = RB + 3; }
        else                     { top = RL - 3; bottom = Random::Int(RT + 3, Level::HEIGHT - 1); }
        fillR(L, left, top, right - left + 1, bottom - top + 1, EMPTY);
        if (top < topMost) {
            topMost = top;
            L.exit = Random::Int(left, right) + (top - 1) * W;
        }
    }
    L.map[L.exit] = LOCKED_EXIT;
    for (int i = 0; i < Level::LENGTH; i++)
        if (L.map[i] == EMPTY && Random::Int(6) == 0)
            L.map[i] = INACTIVE_TRAP;
    fillR(L, RL - 1, RT - 1, RR - RL + 3, RB - RT + 3, WALL);
    fillR(L, RL, RT + 1, RR - RL + 1, RB - RT, EMPTY);
    fillR(L, RL, RT, RR - RL + 1, 1, TOXIC_TRAP);
    L.arenaDoor = Random::Int(RL, RR) + (RB + 1) * W;
    L.map[L.arenaDoor] = DOOR;
    L.entrance = Random::Int(RL + 1, RR - 1) + Random::Int(RT + 1, RB - 1) * W;
    L.map[L.entrance] = ENTRANCE;
    bool pat[Level::LENGTH];
    patch(pat, 0.45f, 6);
    for (int i = 0; i < Level::LENGTH; i++)
        if (L.map[i] == EMPTY && pat[i])
            L.map[i] = WATER;
    L.homeL = RL - 1; L.homeT = RT - 1; L.homeR = RR + 1; L.homeB = RB + 1;
    // decorate
    for (int i = W + 1; i < Level::LENGTH - W; i++) {
        if (L.map[i] == EMPTY) {
            int n = (L.map[i + 1] == WALL) + (L.map[i - 1] == WALL) + (L.map[i + W] == WALL) + (L.map[i - W] == WALL);
            if (Random::Int(8) <= n)
                L.map[i] = EMPTY_DECO;
        }
    }
    for (int i = 0; i < Level::LENGTH; i++)
        if (L.map[i] == WALL && Random::Int(8) == 0)
            L.map[i] = WALL_DECO;
    for (int g = 0; g < 100; g++) {
        int sign = Random::Int(RL, RR) + Random::Int(RT, RB) * W;
        if (sign != L.entrance) { L.map[sign] = SIGN; break; }
    }
}

// CityBossLevel: a long hall with statues and the throne, a library chamber below
static void buildCityBoss(Level& L)
{
    const int TOP = 2, HW = 7, HH = 15, CH = 3, LEFT = (W - HW) / 2, CENTER = LEFT + HW / 2;
    fillR(L, LEFT, TOP, HW, HH, EMPTY);
    fillR(L, CENTER, TOP, 1, HH, EMPTY_SP);
    for (int y = TOP + 1; y < TOP + HH; y += 2) {
        L.map[y * W + CENTER - 2] = STATUE_SP;
        L.map[y * W + CENTER + 2] = STATUE_SP;
    }
    int left = (TOP + HH / 2) * W + CENTER - 2, right = (TOP + HH / 2) * W + CENTER + 2;
    L.map[left] = L.map[right] = PEDESTAL;
    for (int i = left + 1; i < right; i++)
        L.map[i] = EMPTY_SP;
    L.exit = (TOP - 1) * W + CENTER;
    L.map[L.exit] = LOCKED_EXIT;
    L.arenaDoor = (TOP + HH) * W + CENTER;
    L.map[L.arenaDoor] = DOOR;
    fillR(L, LEFT, TOP + HH + 1, HW, CH, EMPTY);
    fillR(L, LEFT, TOP + HH + 1, 1, CH, BOOKSHELF);
    fillR(L, LEFT + HW - 1, TOP + HH + 1, 1, CH, BOOKSHELF);
    L.entrance = (TOP + HH + 2 + Random::Int(CH - 1)) * W + LEFT + Random::Int(HW - 2);
    L.map[L.entrance] = ENTRANCE;
    for (int i = 0; i < Level::LENGTH; i++) {
        if (L.map[i] == EMPTY && Random::Int(10) == 0) L.map[i] = EMPTY_DECO;
        else if (L.map[i] == WALL && Random::Int(8) == 0) L.map[i] = WALL_DECO;
    }
    L.map[L.arenaDoor + W + 1] = SIGN;
}

// HallsBossLevel: five long corridors side by side, a closed 3x3 room in the middle
static void buildHallsBoss(Level& L)
{
    const int RL = W / 2 - 1, RR = W / 2 + 1, RT = Level::HEIGHT / 2 - 1, RB = Level::HEIGHT / 2 + 1;
    for (int i = 0; i < 5; i++) {
        int top = Random::IntRange(2, RT - 1);
        int bottom = Random::IntRange(RB + 1, 22);
        fillR(L, 2 + i * 4, top, 4, bottom - top + 1, EMPTY);
        if (i == 2)
            L.exit = (i * 4 + 3) + (top - 1) * W;
        for (int j = 0; j < 4; j++)
            if (Random::Int(2) == 0) {
                int y = Random::IntRange(top + 1, bottom - 1);
                L.map[i * 4 + j + y * W] = WALL_DECO;
            }
    }
    L.map[L.exit] = LOCKED_EXIT;
    fillR(L, RL - 1, RT - 1, RR - RL + 3, RB - RT + 3, WALL);
    fillR(L, RL, RT, RR - RL + 1, RB - RT + 1, EMPTY);
    L.entrance = Random::Int(RL + 1, RR - 1) + Random::Int(RT + 1, RB - 1) * W;
    L.map[L.entrance] = ENTRANCE;
    bool pat[Level::LENGTH];
    patch(pat, 0.45f, 6);
    for (int i = 0; i < Level::LENGTH; i++)
        if (L.map[i] == EMPTY && pat[i])
            L.map[i] = WATER;
    for (int i = 0; i < Level::LENGTH; i++)
        if (L.map[i] == EMPTY && Random::Int(10) == 0)
            L.map[i] = EMPTY_DECO;
    L.homeL = RL - 1; L.homeT = RT - 1; L.homeR = RR + 1; L.homeB = RB + 1;
}

Level::Level() : depth(1), feeling(NONE), entrance(0), exit(0), vault(-1),
    vaultLeft(0), vaultTop(0), vaultRight(0), vaultBottom(0),
    wantShop(false), shopKeeper(-1), shopLeft(0), shopTop(0), shopRight(0), shopBottom(0),
    bossLayout(false), bossState(0), arenaDoor(-1), bossL(0), bossT(0), bossR(0), bossB(0),
    homeL(0), homeT(0), homeR(0), homeB(0), altar(-1), npc(-1), npcKind(0), ironKeyCell(-1)
{
    for (int i = 0; i < LENGTH; i++) {
        map[i] = Terrain::WALL;
        passable[i] = losBlocking[i] = avoid[i] = water[i] = pit[i] = secret[i] = false;
        visited[i] = mapped[i] = false;
    }
}

int Level::tunnelTile() const
{
    return feeling == CHASM ? EMPTY_SP : EMPTY;
}

void Level::create(int d)
{
    depth = d;
    feeling = NONE;
    vault = -1;
    if (depth > 1) {
        switch (Random::Int(10)) {
        case 0: if (!bossLevel(depth + 1)) feeling = CHASM; break;
        case 1: feeling = WATER; break;
        case 2: feeling = GRASS; break;
        }
    }

    bossLayout = false; bossState = 0; arenaDoor = -1; ironKeyCell = -1; altar = -1; npc = -1; npcKind = 0;
    bossL = bossT = bossR = bossB = homeL = homeT = homeR = homeB = 0;
    shopKeeper = -1;
    if (bossKind() >= 3) {                // fixed layouts
        wantShop = false;
        for (int i = 0; i < LENGTH; i++)
            map[i] = Terrain::WALL;
        if (bossKind() == 3) buildCavesBoss(*this);
        else if (bossKind() == 4) buildCityBoss(*this);
        else buildHallsBoss(*this);
        bossLayout = true;
        buildFlagMaps();
        for (int i = 0; i < LENGTH; i++)
            visited[i] = mapped[i] = false;
        return;
    }
    if (bossKind())
        wantShop = false;
    Builder b(*this);
    for (int attempt = 0; ; attempt++) {
        int fillTile = feeling == CHASM ? (int)Terrain::CHASM : (int)Terrain::WALL;
        for (int i = 0; i < LENGTH; i++)
            map[i] = fillTile;
        vault = -1;
        shopKeeper = -1;
        if (b.build() && (!wantShop || shopKeeper >= 0))
            break;
        if (attempt > 200) {           // should never happen
            feeling = NONE;
            attempt = 0;
        }
    }
    b.decorate();
    buildFlagMaps();

    for (int i = 0; i < LENGTH; i++)
        visited[i] = mapped[i] = false;

    // safety net (about 1 floor in 3000): if the way down or the vault cannot
    // be reached, even through secret doors, build the floor again
    if (!exitReachable()) {
        static int retries = 0;
        if (retries++ < 20) {
            create(d);
            retries--;
            return;
        }
        retries--;
    }
}

bool Level::exitReachable() const
{
    if (bossKind() == 5)                  // the start room is closed until the hero steps out
        return true;
    static bool seen[LENGTH];
    static int queue[LENGTH];
    for (int i = 0; i < LENGTH; i++)
        seen[i] = false;
    int head = 0, tail = 0;
    queue[tail++] = entrance;
    seen[entrance] = true;
    while (head < tail) {
        int c = queue[head++];
        int cx = c % WIDTH;
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int nx = cx + dx, n = c + dx + dy * WIDTH;
                if (nx < 0 || nx >= WIDTH || n < 0 || n >= LENGTH || seen[n])
                    continue;
                if (!passable[n] && !secret[n] && map[n] != LOCKED_DOOR && map[n] != LOCKED_EXIT)
                    continue;
                seen[n] = true;
                queue[tail++] = n;
            }
    }
    if (!seen[exit])
        return false;
    if (shopKeeper >= 0 && !seen[shopKeeper])
        return false;
    if (vault < 0)
        return true;
    // the vault room must be reachable as well
    for (int y = vaultTop + 1; y < vaultBottom; y++)
        for (int x = vaultLeft + 1; x < vaultRight; x++)
            if (seen[x + y * WIDTH])
                return true;
    return false;
}

void Level::buildFlagMaps()
{
    for (int i = 0; i < LENGTH; i++) {
        int f = Terrain::flags[map[i]];
        passable[i]    = (f & PASSABLE) != 0;
        losBlocking[i] = (f & LOS_BLOCKING) != 0;
        secret[i]      = (f & SECRET) != 0;
        avoid[i]       = (f & AVOID) != 0;
        water[i]       = (f & LIQUID) != 0;
        pit[i]         = (f & PIT) != 0;
    }

    int lastRow = LENGTH - WIDTH;
    for (int i = 0; i < WIDTH; i++) {
        passable[i] = avoid[i] = false;
        passable[lastRow + i] = avoid[lastRow + i] = false;
    }
    for (int i = WIDTH; i < lastRow; i += WIDTH) {
        passable[i] = avoid[i] = false;
        passable[i + WIDTH - 1] = avoid[i + WIDTH - 1] = false;
    }

    if (npc >= 0) passable[npc] = false;       // an NPC stands there

    static const int n4[4] = { -WIDTH, +1, +WIDTH, -1 };
    for (int i = WIDTH; i < LENGTH - WIDTH; i++) {
        if (water[i]) {
            int t = WATER_TILES;
            for (int j = 0; j < 4; j++)
                if (Terrain::flags[map[i + n4[j]]] & UNSTITCHABLE)
                    t += 1 << j;
            map[i] = t;
        }
        if (pit[i]) {
            if (!pit[i - WIDTH]) {
                int c = map[i - WIDTH];
                if (c == EMPTY_SP || c == STATUE_SP)
                    map[i] = CHASM_FLOOR_SP;
                else if (water[i - WIDTH])
                    map[i] = CHASM_WATER;
                else if (Terrain::flags[c] & UNSTITCHABLE)
                    map[i] = CHASM_WALL;
                else
                    map[i] = CHASM_FLOOR;
            }
        }
    }
}

void Level::set(int cell, int terrain)
{
    map[cell] = terrain;
    int f = Terrain::flags[terrain];
    passable[cell]    = (f & PASSABLE) != 0;
    losBlocking[cell] = (f & LOS_BLOCKING) != 0;
    secret[cell]      = (f & SECRET) != 0;
    avoid[cell]       = (f & AVOID) != 0;
    water[cell]       = (f & LIQUID) != 0;
    pit[cell]         = (f & PIT) != 0;
}
