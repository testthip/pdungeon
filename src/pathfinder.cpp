// pathfinder.cpp
#include "pathfinder.h"
#include "level.h"

namespace PathFinder {

static const int W = Level::WIDTH;
static const int H = Level::HEIGHT;
static const int DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
static const int DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };

int getStep(int from, int to, const bool* allowed)
{
    if (from == to || to < 0 || to >= Level::LENGTH)
        return -1;

    static int dist[Level::LENGTH];
    static int queue[Level::LENGTH];
    for (int i = 0; i < Level::LENGTH; i++)
        dist[i] = -1;

    // distances from the target back towards the start
    int head = 0, tail = 0;
    dist[to] = 0;
    queue[tail++] = to;
    while (head < tail) {
        int c = queue[head++];
        if (c == from)
            break;
        int cx = c % W, cy = c / W;
        for (int k = 0; k < 8; k++) {
            int nx = cx + DX[k], ny = cy + DY[k];
            if (nx < 0 || ny < 0 || nx >= W || ny >= H)
                continue;
            int n = nx + ny * W;
            if (dist[n] >= 0)
                continue;
            if (n != from && !allowed[n])
                continue;
            dist[n] = dist[c] + 1;
            queue[tail++] = n;
        }
    }
    if (dist[from] < 0)
        return -1;

    // neighbour of 'from' with the smallest distance; straight moves first
    int fx = from % W, fy = from / W;
    int best = -1, bestD = dist[from];
    for (int k = 0; k < 8; k++) {
        int nx = fx + DX[k], ny = fy + DY[k];
        if (nx < 0 || ny < 0 || nx >= W || ny >= H)
            continue;
        int n = nx + ny * W;
        if (dist[n] >= 0 && dist[n] < bestD) {
            bestD = dist[n];
            best = n;
        }
    }
    return best;
}

} // namespace PathFinder
