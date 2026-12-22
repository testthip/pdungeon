// rng.cpp - xorshift32
#include "rng.h"

namespace Random {

static unsigned int state = 2463534242u;

void seed(unsigned int s)
{
    state = s ? s : 2463534242u;
}

static unsigned int next()
{
    unsigned int x = state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state = x;
    return x;
}

float Float()
{
    // 24 random bits -> [0, 1)
    return (next() >> 8) * (1.0f / 16777216.0f);
}

float Float(float max)
{
    return Float() * max;
}

float Float(float min, float max)
{
    return min + Float() * (max - min);
}

int Int(int max)
{
    if (max <= 0)
        return 0;
    return (int)(next() % (unsigned int)max);
}

int Int(int min, int max)
{
    if (max <= min)
        return min;
    return min + Int(max - min);
}

int IntRange(int min, int max)
{
    return Int(min, max + 1);
}

} // namespace Random
