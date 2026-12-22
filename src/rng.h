// rng.h - random numbers, same meaning as com.watabou.utils.Random
#ifndef RNG_H
#define RNG_H

namespace Random {

void seed(unsigned int s);
float Float();                       // [0, 1)
float Float(float max);              // [0, max)
float Float(float min, float max);   // [min, max)
int Int(int max);                    // [0, max)      (0 when max <= 0)
int Int(int min, int max);           // [min, max)    (min when max <= min)
int IntRange(int min, int max);      // [min, max]

} // namespace Random

#endif
