// fov.cpp - port of ShadowCaster.java (Pixel Dungeon, GPLv3)
#include "fov.h"
#include "level.h"
#include <QtCore/qmath.h>

namespace Fov {

static const int WIDTH = Level::WIDTH;
static const int HEIGHT = Level::HEIGHT;

static int rounding[MAX_DISTANCE + 1][MAX_DISTANCE + 1];
static bool roundingReady = false;

static void initRounding()
{
    for (int i = 1; i <= MAX_DISTANCE; i++) {
        for (int j = 1; j <= i; j++) {
            qreal v = i * qCos(qAsin(j / (i + 0.5)));
            int r = qFloor(v + 0.5);              // Math.round
            rounding[i][j] = j < r ? j : r;
        }
        rounding[i][0] = 0;
    }
    roundingReady = true;
}

struct Obstacles
{
    enum { SIZE = (MAX_DISTANCE + 1) * (MAX_DISTANCE + 1) / 2 + 8 };
    float a1[SIZE], a2[SIZE];
    int length, limit;

    void reset() { length = 0; limit = 0; }
    void add(float o1, float o2)
    {
        if (length > limit && o1 <= a2[length - 1]) {
            a2[length - 1] = o2;          // merge neighbouring blocking cells
        } else if (length < SIZE) {
            a1[length] = o1;
            a2[length++] = o2;
        }
    }
    bool isBlocked(float a) const
    {
        for (int i = 0; i < limit; i++)
            if (a >= a1[i] && a <= a2[i])
                return true;
        return false;
    }
    void nextRow() { limit = length; }
};

static Obstacles obs;

static void scanSector(int cx, int cy, int m1, int m2, int m3, int m4,
                       const bool* los, bool* fov, int distance)
{
    obs.reset();
    const int* limits = rounding[distance];
    for (int p = 1; p <= distance; p++) {
        float dq2 = 0.5f / p;
        int pp = limits[p];
        for (int q = 0; q <= pp; q++) {
            int x = cx + q * m1 + p * m3;
            int y = cy + p * m2 + q * m4;
            if (y >= 0 && y < HEIGHT && x >= 0 && x < WIDTH) {
                float a0 = (float)q / p;
                float a1 = a0 - dq2;
                float a2 = a0 + dq2;
                int pos = y * WIDTH + x;
                if (!(obs.isBlocked(a0) && obs.isBlocked(a1) && obs.isBlocked(a2)))
                    fov[pos] = true;
                if (los[pos])
                    obs.add(a1, a2);
            }
        }
        obs.nextRow();
    }
}

void castShadow(int x, int y, const bool* los, bool* fov, int distance)
{
    if (!roundingReady)
        initRounding();
    if (distance > MAX_DISTANCE) distance = MAX_DISTANCE;
    if (distance < 1) distance = 1;

    for (int i = 0; i < Level::LENGTH; i++)
        fov[i] = false;
    fov[y * WIDTH + x] = true;

    scanSector(x, y, +1, +1, 0, 0, los, fov, distance);
    scanSector(x, y, -1, +1, 0, 0, los, fov, distance);
    scanSector(x, y, +1, -1, 0, 0, los, fov, distance);
    scanSector(x, y, -1, -1, 0, 0, los, fov, distance);
    scanSector(x, y, 0, 0, +1, +1, los, fov, distance);
    scanSector(x, y, 0, 0, -1, +1, los, fov, distance);
    scanSector(x, y, 0, 0, +1, -1, los, fov, distance);
    scanSector(x, y, 0, 0, -1, -1, los, fov, distance);
}

} // namespace Fov
