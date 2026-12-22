// mob.cpp - monster table (Pixel Dungeon, GPLv3: actors/mobs/*, sprites/*Sprite.java)
#include "mob.h"
#include "rng.h"

// frames and speeds from RatSprite, GnollSprite, CrabSprite
static const int RAT_IDLE[] = { 0, 0, 0, 1 };
static const int RAT_RUN[]  = { 6, 7, 8, 9, 10 };
static const int RAT_ATK[]  = { 2, 3, 4, 5, 0 };
static const int RAT_DIE[]  = { 11, 12, 13, 14 };
static const Anim ratIdle = { RAT_IDLE, 4, 2.0f, true };
static const Anim ratRun  = { RAT_RUN, 5, 10.0f, true };
static const Anim ratAtk  = { RAT_ATK, 5, 15.0f, false };
static const Anim ratDie  = { RAT_DIE, 4, 10.0f, false };

static const int GNOLL_IDLE[] = { 0, 0, 0, 1, 0, 0, 1, 1 };
static const int GNOLL_RUN[]  = { 4, 5, 6, 7 };
static const int GNOLL_ATK[]  = { 2, 3, 0 };
static const int GNOLL_DIE[]  = { 8, 9, 10 };
static const Anim gnollIdle = { GNOLL_IDLE, 8, 2.0f, true };
static const Anim gnollRun  = { GNOLL_RUN, 4, 12.0f, true };
static const Anim gnollAtk  = { GNOLL_ATK, 3, 12.0f, false };
static const Anim gnollDie  = { GNOLL_DIE, 3, 12.0f, false };

static const int CRAB_IDLE[] = { 0, 1, 0, 2 };
static const int CRAB_RUN[]  = { 3, 4, 5, 6 };
static const int CRAB_ATK[]  = { 7, 8, 9 };
static const int CRAB_DIE[]  = { 10, 11, 12, 13 };
static const Anim crabIdle = { CRAB_IDLE, 4, 5.0f, true };
static const Anim crabRun  = { CRAB_RUN, 4, 15.0f, true };
static const Anim crabAtk  = { CRAB_ATK, 3, 12.0f, false };
static const Anim crabDie  = { CRAB_DIE, 4, 12.0f, false };

// frames and speeds from the *Sprite.java files
static const int skelIdle_F[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3 };
static const Anim skelIdle = { skelIdle_F, 16, 12.0f, true };
static const int skelRun_F[] = { 4, 5, 6, 7, 8, 9 };
static const Anim skelRun = { skelRun_F, 6, 15.0f, true };
static const int skelAtk_F[] = { 14, 15, 16 };
static const Anim skelAtk = { skelAtk_F, 3, 15.0f, false };
static const int skelDie_F[] = { 10, 11, 12, 13 };
static const Anim skelDie = { skelDie_F, 4, 12.0f, false };
static const int thiefIdle_F[] = { 0, 0, 0, 1, 0, 0, 0, 0, 1 };
static const Anim thiefIdle = { thiefIdle_F, 9, 1.0f, true };
static const int thiefRun_F[] = { 0, 0, 2, 3, 3, 4 };
static const Anim thiefRun = { thiefRun_F, 6, 15.0f, true };
static const int thiefAtk_F[] = { 10, 11, 12, 0 };
static const Anim thiefAtk = { thiefAtk_F, 4, 12.0f, false };
static const int thiefDie_F[] = { 5, 6, 7, 8, 9 };
static const Anim thiefDie = { thiefDie_F, 5, 10.0f, false };
static const int swarmIdle_F[] = { 0, 1, 2, 3, 4, 5 };
static const Anim swarmIdle = { swarmIdle_F, 6, 15.0f, true };
static const int swarmRun_F[] = { 0, 1, 2, 3, 4, 5 };
static const Anim swarmRun = { swarmRun_F, 6, 15.0f, true };
static const int swarmAtk_F[] = { 6, 7, 8, 9 };
static const Anim swarmAtk = { swarmAtk_F, 4, 20.0f, false };
static const int swarmDie_F[] = { 10, 11, 12, 13, 14 };
static const Anim swarmDie = { swarmDie_F, 5, 15.0f, false };
static const int shamanIdle_F[] = { 0, 0, 0, 1, 0, 0, 1, 1 };
static const Anim shamanIdle = { shamanIdle_F, 8, 2.0f, true };
static const int shamanRun_F[] = { 4, 5, 6, 7 };
static const Anim shamanRun = { shamanRun_F, 4, 12.0f, true };
static const int shamanAtk_F[] = { 2, 3, 0 };
static const Anim shamanAtk = { shamanAtk_F, 3, 12.0f, false };
static const int shamanDie_F[] = { 8, 9, 10 };
static const Anim shamanDie = { shamanDie_F, 3, 12.0f, false };
static const int batIdle_F[] = { 0, 1 };
static const Anim batIdle = { batIdle_F, 2, 8.0f, true };
static const int batRun_F[] = { 0, 1 };
static const Anim batRun = { batRun_F, 2, 12.0f, true };
static const int batAtk_F[] = { 2, 3, 0, 1 };
static const Anim batAtk = { batAtk_F, 4, 12.0f, false };
static const int batDie_F[] = { 4, 5, 6 };
static const Anim batDie = { batDie_F, 3, 12.0f, false };
static const int bruteIdle_F[] = { 0, 0, 0, 1, 0, 0, 1, 1 };
static const Anim bruteIdle = { bruteIdle_F, 8, 2.0f, true };
static const int bruteRun_F[] = { 4, 5, 6, 7 };
static const Anim bruteRun = { bruteRun_F, 4, 12.0f, true };
static const int bruteAtk_F[] = { 2, 3, 0 };
static const Anim bruteAtk = { bruteAtk_F, 3, 12.0f, false };
static const int bruteDie_F[] = { 8, 9, 10 };
static const Anim bruteDie = { bruteDie_F, 3, 12.0f, false };
static const int spinnerIdle_F[] = { 0, 0, 0, 0, 0, 1, 0, 1 };
static const Anim spinnerIdle = { spinnerIdle_F, 8, 10.0f, true };
static const int spinnerRun_F[] = { 0, 2, 0, 3 };
static const Anim spinnerRun = { spinnerRun_F, 4, 15.0f, true };
static const int spinnerAtk_F[] = { 0, 4, 5, 0 };
static const Anim spinnerAtk = { spinnerAtk_F, 4, 12.0f, false };
static const int spinnerDie_F[] = { 6, 7, 8, 9 };
static const Anim spinnerDie = { spinnerDie_F, 4, 12.0f, false };
static const int elemIdle_F[] = { 0, 1, 2 };
static const Anim elemIdle = { elemIdle_F, 3, 10.0f, true };
static const int elemRun_F[] = { 0, 1, 3 };
static const Anim elemRun = { elemRun_F, 3, 12.0f, true };
static const int elemAtk_F[] = { 4, 5, 6 };
static const Anim elemAtk = { elemAtk_F, 3, 15.0f, false };
static const int elemDie_F[] = { 7, 8, 9, 10, 11, 12, 13, 12 };
static const Anim elemDie = { elemDie_F, 8, 15.0f, false };
static const int monkIdle_F[] = { 1, 0, 1, 2 };
static const Anim monkIdle = { monkIdle_F, 4, 6.0f, true };
static const int monkRun_F[] = { 11, 12, 13, 14, 15, 16 };
static const Anim monkRun = { monkRun_F, 6, 15.0f, true };
static const int monkAtk_F[] = { 3, 4, 3, 4 };
static const Anim monkAtk = { monkAtk_F, 4, 12.0f, false };
static const int monkDie_F[] = { 1, 7, 8, 8, 9, 10 };
static const Anim monkDie = { monkDie_F, 6, 15.0f, false };
static const int warlockIdle_F[] = { 0, 0, 0, 1, 0, 0, 1, 1 };
static const Anim warlockIdle = { warlockIdle_F, 8, 2.0f, true };
static const int warlockRun_F[] = { 0, 2, 3, 4 };
static const Anim warlockRun = { warlockRun_F, 4, 15.0f, true };
static const int warlockAtk_F[] = { 0, 5, 6 };
static const Anim warlockAtk = { warlockAtk_F, 3, 12.0f, false };
static const int warlockDie_F[] = { 0, 7, 8, 8, 9, 10 };
static const Anim warlockDie = { warlockDie_F, 6, 15.0f, false };
static const int golemIdle_F[] = { 0, 1 };
static const Anim golemIdle = { golemIdle_F, 2, 4.0f, true };
static const int golemRun_F[] = { 2, 3, 4, 5 };
static const Anim golemRun = { golemRun_F, 4, 12.0f, true };
static const int golemAtk_F[] = { 6, 7, 8 };
static const Anim golemAtk = { golemAtk_F, 3, 10.0f, false };
static const int golemDie_F[] = { 9, 10, 11, 12, 13 };
static const Anim golemDie = { golemDie_F, 5, 15.0f, false };
static const int succIdle_F[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 2, 2, 2, 1 };
static const Anim succIdle = { succIdle_F, 20, 8.0f, true };
static const int succRun_F[] = { 3, 4, 5, 6, 7, 8 };
static const Anim succRun = { succRun_F, 6, 15.0f, true };
static const int succAtk_F[] = { 9, 10, 11 };
static const Anim succAtk = { succAtk_F, 3, 12.0f, false };
static const int succDie_F[] = { 12 };
static const Anim succDie = { succDie_F, 1, 10.0f, false };
static const int eyeIdle_F[] = { 0, 1, 2 };
static const Anim eyeIdle = { eyeIdle_F, 3, 8.0f, true };
static const int eyeRun_F[] = { 5, 6 };
static const Anim eyeRun = { eyeRun_F, 2, 12.0f, true };
static const int eyeAtk_F[] = { 4, 3 };
static const Anim eyeAtk = { eyeAtk_F, 2, 8.0f, false };
static const int eyeDie_F[] = { 7, 8, 9 };
static const Anim eyeDie = { eyeDie_F, 3, 8.0f, false };
static const int scorpIdle_F[] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 1, 2, 1, 2 };
static const Anim scorpIdle = { scorpIdle_F, 14, 12.0f, true };
static const int scorpRun_F[] = { 5, 5, 6, 6 };
static const Anim scorpRun = { scorpRun_F, 4, 8.0f, true };
static const int scorpAtk_F[] = { 0, 3, 4 };
static const Anim scorpAtk = { scorpAtk_F, 3, 15.0f, false };
static const int scorpDie_F[] = { 0, 7, 8, 9, 10 };
static const Anim scorpDie = { scorpDie_F, 5, 12.0f, false };

static const int gooIdle_F[] = { 0, 1 };
static const Anim gooIdle = { gooIdle_F, 2, 10.0f, true };
static const int gooRun_F[] = { 0, 1 };
static const Anim gooRun = { gooRun_F, 2, 10.0f, true };
static const int gooAtk_F[] = { 5, 0, 6 };
static const Anim gooAtk = { gooAtk_F, 3, 10.0f, false };
static const int gooDie_F[] = { 2, 3, 4 };
static const Anim gooDie = { gooDie_F, 3, 10.0f, false };
static const int tenguIdle_F[] = { 0, 0, 0, 1 };
static const Anim tenguIdle = { tenguIdle_F, 4, 2.0f, true };
static const int tenguRun_F[] = { 2, 3, 4, 5, 0 };
static const Anim tenguRun = { tenguRun_F, 5, 15.0f, true };
static const int tenguAtk_F[] = { 6, 7, 7, 0 };
static const Anim tenguAtk = { tenguAtk_F, 4, 15.0f, false };
static const int tenguDie_F[] = { 8, 9, 10, 10, 10, 10, 10, 10 };
static const Anim tenguDie = { tenguDie_F, 8, 8.0f, false };
static const int dmIdle_F[] = { 0, 1 };
static const Anim dmIdle = { dmIdle_F, 2, 10.0f, true };
static const int dmRun_F[] = { 2, 3 };
static const Anim dmRun = { dmRun_F, 2, 10.0f, true };
static const int dmAtk_F[] = { 4, 5, 6 };
static const Anim dmAtk = { dmAtk_F, 3, 15.0f, false };
static const int dmDie_F[] = { 0, 7, 0, 7, 0, 7, 0, 7, 0, 7, 0, 7, 8 };
static const Anim dmDie = { dmDie_F, 13, 20.0f, false };
static const int kingIdle_F[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2 };
static const Anim kingIdle = { kingIdle_F, 14, 12.0f, true };
static const int kingRun_F[] = { 3, 4, 5, 6, 7, 8 };
static const Anim kingRun = { kingRun_F, 6, 15.0f, true };
static const int kingAtk_F[] = { 9, 10, 11 };
static const Anim kingAtk = { kingAtk_F, 3, 15.0f, false };
static const int kingDie_F[] = { 12, 13, 14, 15 };
static const Anim kingDie = { kingDie_F, 4, 8.0f, false };
static const int undeadIdle_F[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3 };
static const Anim undeadIdle = { undeadIdle_F, 16, 12.0f, true };
static const int undeadRun_F[] = { 4, 5, 6, 7, 8, 9 };
static const Anim undeadRun = { undeadRun_F, 6, 15.0f, true };
static const int undeadAtk_F[] = { 14, 15, 16 };
static const Anim undeadAtk = { undeadAtk_F, 3, 15.0f, false };
static const int undeadDie_F[] = { 10, 11, 12, 13 };
static const Anim undeadDie = { undeadDie_F, 4, 12.0f, false };
static const int yogIdle_F[] = { 0, 1, 2, 2, 1, 0, 3, 4, 4, 3, 0, 5, 6, 6, 5 };
static const Anim yogIdle = { yogIdle_F, 15, 8.0f, true };
static const int yogRun_F[] = { 0 };
static const Anim yogRun = { yogRun_F, 1, 1.0f, true };
static const int yogAtk_F[] = { 0 };
static const Anim yogAtk = { yogAtk_F, 1, 1.0f, false };
static const int yogDie_F[] = { 0, 7, 8, 9 };
static const Anim yogDie = { yogDie_F, 4, 8.0f, false };
static const int bfistIdle_F[] = { 0, 0, 1 };
static const Anim bfistIdle = { bfistIdle_F, 3, 8.0f, true };
static const int bfistRun_F[] = { 0, 1 };
static const Anim bfistRun = { bfistRun_F, 2, 12.0f, true };
static const int bfistAtk_F[] = { 0, 5, 6 };
static const Anim bfistAtk = { bfistAtk_F, 3, 12.0f, false };
static const int bfistDie_F[] = { 0, 2, 3, 4 };
static const Anim bfistDie = { bfistDie_F, 4, 10.0f, false };
static const int rfistIdle_F[] = { 0, 0, 1 };
static const Anim rfistIdle = { rfistIdle_F, 3, 8.0f, true };
static const int rfistRun_F[] = { 0, 1 };
static const Anim rfistRun = { rfistRun_F, 2, 12.0f, true };
static const int rfistAtk_F[] = { 0 };
static const Anim rfistAtk = { rfistAtk_F, 1, 12.0f, false };
static const int rfistDie_F[] = { 0, 2, 3, 4 };
static const Anim rfistDie = { rfistDie_F, 4, 10.0f, false };
static const int larvaIdle_F[] = { 4, 4, 4, 4, 4, 5, 5 };
static const Anim larvaIdle = { larvaIdle_F, 7, 8.0f, true };
static const int larvaRun_F[] = { 0, 1, 2, 3 };
static const Anim larvaRun = { larvaRun_F, 4, 15.0f, true };
static const int larvaAtk_F[] = { 6, 5, 7 };
static const Anim larvaAtk = { larvaAtk_F, 3, 12.0f, false };
static const int larvaDie_F[] = { 8 };
static const Anim larvaDie = { larvaDie_F, 1, 10.0f, false };

// Shattered Pixel Dungeon: SnakeSprite, SlimeSprite, WraithSprite
static const int snakeIdle_F[] = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 1,1,1,1,1,1,1,1,1,1,2,3,2,1,1 };
static const Anim snakeIdle = { snakeIdle_F, 30, 10.0f, true };
static const int snakeRun_F[] = { 4, 5, 6, 7 };
static const Anim snakeRun = { snakeRun_F, 4, 8.0f, true };
static const int snakeAtk_F[] = { 8, 9, 10, 9, 0 };
static const Anim snakeAtk = { snakeAtk_F, 5, 15.0f, false };
static const int snakeDie_F[] = { 11, 12, 13 };
static const Anim snakeDie = { snakeDie_F, 3, 10.0f, false };
static const int slimeIdle_F[] = { 0, 1, 1, 0 };
static const Anim slimeIdle = { slimeIdle_F, 4, 3.0f, true };
static const int slimeRun_F[] = { 0, 2, 3, 3, 2, 0 };
static const Anim slimeRun = { slimeRun_F, 6, 10.0f, true };
static const int slimeAtk_F[] = { 2, 3, 4, 6, 5 };
static const Anim slimeAtk = { slimeAtk_F, 5, 15.0f, false };
static const int slimeDie_F[] = { 0, 5, 6, 7 };
static const Anim slimeDie = { slimeDie_F, 4, 10.0f, false };
static const int wraithIdle_F[] = { 0, 1 };
static const Anim wraithIdle = { wraithIdle_F, 2, 5.0f, true };
static const int wraithRun_F[] = { 0, 1 };
static const Anim wraithRun = { wraithRun_F, 2, 10.0f, true };
static const int wraithAtk_F[] = { 0, 2, 3 };
static const Anim wraithAtk = { wraithAtk_F, 3, 10.0f, false };
static const int wraithDie_F[] = { 0, 4, 5, 6, 7 };
static const Anim wraithDie = { wraithDie_F, 5, 8.0f, false };

// Shattered: AlbinoSprite (rat sheet row 2), HermitCrabSprite (crab row 2), CausticSlimeSprite (slime row 2)
static const int albIdle_F[] = { 0, 0, 0, 1 };
static const Anim albIdle = { albIdle_F, 4, 2.0f, true };
static const int albRun_F[] = { 6, 7, 8, 9, 10 };
static const Anim albRun = { albRun_F, 5, 10.0f, true };
static const int albAtk_F[] = { 2, 3, 4, 5 };
static const Anim albAtk = { albAtk_F, 4, 15.0f, false };
static const int albDie_F[] = { 11, 12, 13, 14 };
static const Anim albDie = { albDie_F, 4, 10.0f, false };
static const int hermIdle_F[] = { 0, 1, 0, 2 };
static const Anim hermIdle = { hermIdle_F, 4, 5.0f, true };
static const int hermRun_F[] = { 3, 4, 5, 6 };
static const Anim hermRun = { hermRun_F, 4, 15.0f, true };
static const int hermAtk_F[] = { 7, 8, 9 };
static const Anim hermAtk = { hermAtk_F, 3, 12.0f, false };
static const int hermDie_F[] = { 10, 11, 12, 13 };
static const Anim hermDie = { hermDie_F, 4, 12.0f, false };
static const int causIdle_F[] = { 0, 1, 1, 0 };
static const Anim causIdle = { causIdle_F, 4, 3.0f, true };
static const int causRun_F[] = { 0, 2, 3, 3, 2, 0 };
static const Anim causRun = { causRun_F, 6, 10.0f, true };
static const int causAtk_F[] = { 2, 3, 4, 6, 5 };
static const Anim causAtk = { causAtk_F, 5, 15.0f, false };
static const int causDie_F[] = { 0, 5, 6, 7 };
static const Anim causDie = { causDie_F, 4, 10.0f, false };

// Shattered: GnollGuardSprite, GhoulSprite, NecromancerSprite, RipperSprite
static const int guardIdle_F[] = { 0, 0, 0, 1, 0, 0, 1, 1 };
static const Anim guardIdle = { guardIdle_F, 8, 2.0f, true };
static const int guardRun_F[] = { 4, 5, 6, 7 };
static const Anim guardRun = { guardRun_F, 4, 12.0f, true };
static const int guardAtk_F[] = { 2, 3, 0 };
static const Anim guardAtk = { guardAtk_F, 3, 12.0f, false };
static const int guardDie_F[] = { 8, 9, 10 };
static const Anim guardDie = { guardDie_F, 3, 12.0f, false };
static const int ghoulIdle_F[] = { 0, 0, 0, 1 };
static const Anim ghoulIdle = { ghoulIdle_F, 4, 2.0f, true };
static const int ghoulRun_F[] = { 2, 3, 4, 5, 6, 7 };
static const Anim ghoulRun = { ghoulRun_F, 6, 12.0f, true };
static const int ghoulAtk_F[] = { 0, 8, 9 };
static const Anim ghoulAtk = { ghoulAtk_F, 3, 12.0f, false };
static const int ghoulDie_F[] = { 0, 10, 11, 12 };
static const Anim ghoulDie = { ghoulDie_F, 4, 15.0f, false };
static const int necroIdle_F[] = { 0, 0, 0, 1, 0, 0, 0, 0, 1 };
static const Anim necroIdle = { necroIdle_F, 9, 1.0f, true };
static const int necroRun_F[] = { 0, 0, 0, 2, 3, 4 };
static const Anim necroRun = { necroRun_F, 6, 8.0f, true };
static const int necroAtk_F[] = { 5, 6, 7, 8 };
static const Anim necroAtk = { necroAtk_F, 4, 10.0f, false };
static const int necroDie_F[] = { 9, 10, 11, 12 };
static const Anim necroDie = { necroDie_F, 4, 10.0f, false };
static const int ripIdle_F[] = { 1, 0, 1, 2 };
static const Anim ripIdle = { ripIdle_F, 4, 4.0f, true };
static const int ripRun_F[] = { 3, 4, 5, 6, 7, 8 };
static const Anim ripRun = { ripRun_F, 6, 15.0f, true };
static const int ripAtk_F[] = { 0, 9, 10, 9 };
static const Anim ripAtk = { ripAtk_F, 4, 12.0f, false };
static const int ripDie_F[] = { 1, 13, 14, 15, 16 };
static const Anim ripDie = { ripDie_F, 5, 15.0f, false };

//   name, sheet, fw, fh, HT, def, atk, dmg min-max, dr, exp, maxLvl, speed, flying, ranged, rMin, rMax
static const MobInfo INFO[MOB_TYPES] = {
    { "หนูท่อ", ":/assets/rat.png", 16, 15,   8, 3,  8, 1, 5, 1, 1, 5, 1.0f, false, RNG_NONE, 0, 0,
      &ratIdle, &ratRun, &ratAtk, &ratDie, 0 },
    { "กนอลล์", ":/assets/gnoll.png", 12, 15, 12, 4, 11, 2, 5, 2, 2, 8, 1.0f, false, RNG_NONE, 0, 0,
      &gnollIdle, &gnollRun, &gnollAtk, &gnollDie, 0 },
    { "ปูท่อ", ":/assets/crab.png", 16, 16,  15, 5, 12, 3, 6, 4, 3, 9, 2.0f, false, RNG_NONE, 0, 0,
      &crabIdle, &crabRun, &crabAtk, &crabDie, 0 },
    { "โครงกระดูก", ":/assets/skeleton.png", 12, 15, 25, 9, 12, 3, 8, 5, 5, 10, 1.0f, false, RNG_NONE, 0, 0,
      &skelIdle, &skelRun, &skelAtk, &skelDie, 0 },
    { "หัวขโมย", ":/assets/thief.png", 12, 13, 20, 12, 12, 1, 7, 3, 5, 10, 1.0f, false, RNG_NONE, 0, 0,
      &thiefIdle, &thiefRun, &thiefAtk, &thiefDie, 0 },
    { "ฝูงแมลงวัน", ":/assets/swarm.png", 16, 16, 80, 5, 12, 1, 4, 0, 1, 10, 1.0f, true, RNG_NONE, 0, 0,
      &swarmIdle, &swarmRun, &swarmAtk, &swarmDie, 0 },
    { "หมอผีกนอลล์", ":/assets/shaman.png", 12, 15, 18, 8, 11, 2, 6, 4, 6, 14, 1.0f, false, RNG_LIGHTNING, 2, 12,
      &shamanIdle, &shamanRun, &shamanAtk, &shamanDie, 0 },
    { "ค้างคาวแวมไพร์", ":/assets/bat.png", 15, 15, 30, 15, 16, 6, 12, 4, 7, 15, 2.0f, true, RNG_NONE, 0, 0,
      &batIdle, &batRun, &batAtk, &batDie, 0 },
    { "กนอลล์ยักษ์", ":/assets/brute.png", 12, 16, 40, 15, 20, 8, 18, 8, 8, 15, 1.0f, false, RNG_NONE, 0, 0,
      &bruteIdle, &bruteRun, &bruteAtk, &bruteDie, 0 },
    { "แมงมุมถ้ำ", ":/assets/spinner.png", 16, 16, 50, 14, 20, 12, 16, 6, 9, 16, 1.0f, false, RNG_NONE, 0, 0,
      &spinnerIdle, &spinnerRun, &spinnerAtk, &spinnerDie, 0 },
    { "ภูตไฟ", ":/assets/elemental.png", 12, 14, 65, 20, 25, 16, 20, 5, 10, 20, 1.0f, true, RNG_NONE, 0, 0,
      &elemIdle, &elemRun, &elemAtk, &elemDie, 0 },
    { "พระคนแคระ", ":/assets/monk.png", 15, 14, 70, 30, 30, 12, 16, 2, 11, 21, 1.0f, false, RNG_NONE, 0, 0,
      &monkIdle, &monkRun, &monkAtk, &monkDie, 0 },
    { "จอมเวทคนแคระ", ":/assets/warlock.png", 12, 15, 70, 18, 25, 12, 20, 8, 11, 21, 1.0f, false, RNG_BOLT, 12, 20,
      &warlockIdle, &warlockRun, &warlockAtk, &warlockDie, 0 },
    { "โกเลม", ":/assets/golem.png", 16, 16, 85, 18, 28, 20, 40, 12, 12, 22, 1.0f, false, RNG_NONE, 0, 0,
      &golemIdle, &golemRun, &golemAtk, &golemDie, 0 },
    { "ซัคคิวบัส", ":/assets/succubus.png", 12, 15, 80, 25, 40, 15, 25, 10, 12, 25, 1.0f, false, RNG_NONE, 0, 0,
      &succIdle, &succRun, &succAtk, &succDie, 0 },
    { "ตาปีศาจ", ":/assets/eye.png", 16, 18, 100, 20, 30, 14, 20, 10, 13, 25, 1.0f, true, RNG_BEAM, 14, 20,
      &eyeIdle, &eyeRun, &eyeAtk, &eyeDie, 0 },
    { "แมงป่องยักษ์", ":/assets/scorpio.png", 18, 17, 95, 24, 36, 20, 32, 16, 14, 25, 1.0f, false, RNG_SPIT, 20, 32,
      &scorpIdle, &scorpRun, &scorpAtk, &scorpDie, 0 },
    { "กู สไลม์ยักษ์", ":/assets/goo.png", 20, 14, 80, 12, 15, 2, 12, 2, 10, 30, 1.0f, false, RNG_NONE, 0, 0,
      &gooIdle, &gooRun, &gooAtk, &gooDie, MF_BOSS | MF_ACT },
    { "เท็งงุ", ":/assets/tengu.png", 14, 16, 120, 20, 20, 8, 15, 5, 20, 30, 1.0f, false, RNG_DART, 6, 12,
      &tenguIdle, &tenguRun, &tenguAtk, &tenguDie, MF_BOSS },
    { "DM-300", ":/assets/dm300.png", 22, 20, 200, 18, 28, 18, 24, 10, 30, 30, 1.0f, false, RNG_NONE, 0, 0,
      &dmIdle, &dmRun, &dmAtk, &dmDie, MF_BOSS | MF_ACT },
    { "ราชาคนแคระ", ":/assets/king.png", 16, 16, 300, 25, 32, 20, 38, 14, 40, 30, 1.0f, false, RNG_NONE, 0, 0,
      &kingIdle, &kingRun, &kingAtk, &kingDie, MF_BOSS | MF_ACT },
    { "อันเดด", ":/assets/undead.png", 12, 16, 28, 15, 16, 12, 16, 5, 0, 30, 1.0f, false, RNG_NONE, 0, 0,
      &undeadIdle, &undeadRun, &undeadAtk, &undeadDie, 0 },
    { "ยอก-ดเซวา", ":/assets/yog.png", 20, 19, 300, 25, 0, 0, 0, 15, 50, 30, 1.0f, false, RNG_NONE, 0, 0,
      &yogIdle, &yogRun, &yogAtk, &yogDie, MF_BOSS | MF_IMMOBILE | MF_ACT },
    { "กำปั้นเพลิง", ":/assets/burning_fist.png", 24, 17, 200, 25, 36, 20, 32, 15, 0, 30, 1.0f, false, RNG_NONE, 0, 0,
      &bfistIdle, &bfistRun, &bfistAtk, &bfistDie, 0 },
    { "กำปั้นเน่า", ":/assets/rotting_fist.png", 24, 17, 300, 25, 36, 24, 36, 15, 0, 30, 1.0f, false, RNG_NONE, 0, 0,
      &rfistIdle, &rfistRun, &rfistAtk, &rfistDie, 0 },
    { "ตัวอ่อนยอก", ":/assets/larva.png", 12, 8, 25, 20, 30, 14, 18, 4, 5, 30, 1.0f, false, RNG_NONE, 0, 0,
      &larvaIdle, &larvaRun, &larvaAtk, &larvaDie, 0 },
    { "งู", ":/assets/snake.png", 12, 11, 4, 25, 10, 1, 4, 0, 2, 7, 1.0f, false, RNG_NONE, 0, 0,
      &snakeIdle, &snakeRun, &snakeAtk, &snakeDie, 0 },
    { "สไลม์", ":/assets/slime.png", 14, 12, 20, 5, 12, 2, 5, 0, 4, 9, 1.0f, false, RNG_NONE, 0, 0,
      &slimeIdle, &slimeRun, &slimeAtk, &slimeDie, 0 },
    { "วิญญาณเร่ร่อน", ":/assets/wraith.png", 14, 15, 1, 70, 16, 4, 8, 0, 0, 0, 1.0f, true, RNG_NONE, 0, 0,
      &wraithIdle, &wraithRun, &wraithAtk, &wraithDie, 0 },
    { "หนูเผือก", ":/assets/albino.png", 16, 15, 12, 2, 8, 1, 4, 1, 2, 5, 1.0f, false, RNG_NONE, 0, 0,
      &albIdle, &albRun, &albAtk, &albDie, 0 },
    { "ปูเสฉวน", ":/assets/hermit.png", 16, 16, 25, 5, 12, 1, 7, 6, 3, 9, 1.0f, false, RNG_NONE, 0, 0,
      &hermIdle, &hermRun, &hermAtk, &hermDie, 0 },
    { "สไลม์กัดกร่อน", ":/assets/caustic.png", 14, 12, 20, 5, 12, 2, 5, 0, 4, 9, 1.0f, false, RNG_NONE, 0, 0,
      &causIdle, &causRun, &causAtk, &causDie, 0 },
    { "ยามกนอลล์", ":/assets/gnoll_guard.png", 12, 16, 35, 15, 20, 6, 12, 6, 7, -2, 1.0f, false, RNG_NONE, 0, 0,
      &guardIdle, &guardRun, &guardAtk, &guardDie, 0 },
    { "กูล", ":/assets/ghoul.png", 12, 14, 45, 20, 24, 16, 22, 4, 5, 20, 1.0f, false, RNG_NONE, 0, 0,
      &ghoulIdle, &ghoulRun, &ghoulAtk, &ghoulDie, 0 },
    { "นักเรียกวิญญาณ", ":/assets/necromancer.png", 16, 16, 40, 14, 0, 0, 0, 5, 7, 14, 1.0f, false, RNG_NONE, 0, 0,
      &necroIdle, &necroRun, &necroAtk, &necroDie, 0 },
    { "ปีศาจฉีก", ":/assets/ripper.png", 15, 14, 60, 22, 30, 15, 25, 4, 9, -2, 1.0f, false, RNG_NONE, 0, 0,
      &ripIdle, &ripRun, &ripAtk, &ripDie, 0 },
    { "โครงกระดูกอัญเชิญ", ":/assets/necroskel.png", 12, 15, 25, 9, 12, 2, 10, 5, 0, -5, 1.0f, false, RNG_NONE, 0, 0,
      &skelIdle, &skelRun, &skelAtk, &skelDie, 0 },
};

const MobInfo& mobInfo(int type)
{
    if (type < 0 || type >= MOB_TYPES)
        type = 0;
    return INFO[type];
}

// Bestiary.mobClass: chances per floor. Boss floors (5,10,15,20,25) use the
// floor above until the bosses come in M5b; 21 is the Imp's town (Succubus/Eye).
int randomMobType(int depth)
{
    if (depth % 5 == 0 && depth < 26) depth--;
    if (depth == 21) depth = 22;
    struct C { int t; float c; };
    static const C D1[] = { {MOB_RAT,1} };
    static const C D2[] = { {MOB_RAT,1},{MOB_GNOLL,1},{MOB_SNAKE,0.5f},{MOB_ALBINO,0.1f} };
    static const C D3[] = { {MOB_RAT,1},{MOB_GNOLL,2},{MOB_CRAB,1},{MOB_SNAKE,1},{MOB_SLIME,0.3f},{MOB_ALBINO,0.2f},{MOB_HERMIT,0.3f},{MOB_SWARM,0.02f} };
    static const C D4[] = { {MOB_RAT,1},{MOB_GNOLL,2},{MOB_CRAB,3},{MOB_SNAKE,1},{MOB_SLIME,1},{MOB_ALBINO,0.3f},{MOB_HERMIT,0.5f},{MOB_CAUSTIC,0.3f},{MOB_SWARM,0.02f},{MOB_SKELETON,0.01f},{MOB_THIEF,0.01f} };
    static const C D6[] = { {MOB_SKELETON,4},{MOB_THIEF,2},{MOB_SWARM,1},{MOB_SHAMAN,0.2f},{MOB_SLIME,1},{MOB_CAUSTIC,1},{MOB_WRAITH,0.2f},{MOB_NECRO,0.3f} };
    static const C D7[] = { {MOB_SKELETON,3},{MOB_SHAMAN,1},{MOB_THIEF,1},{MOB_SWARM,1} };
    static const C D8[] = { {MOB_SKELETON,3},{MOB_SHAMAN,2},{MOB_GNOLL,1},{MOB_THIEF,1},{MOB_SWARM,1},{MOB_SLIME,1},{MOB_WRAITH,0.5f},{MOB_NECRO,0.5f},{MOB_GNOLL_GUARD,0.3f},{MOB_BAT,0.02f} };
    static const C D9[] = { {MOB_SKELETON,3},{MOB_SHAMAN,3},{MOB_THIEF,1},{MOB_SWARM,1},{MOB_WRAITH,1},{MOB_NECRO,0.7f},{MOB_GNOLL_GUARD,0.5f},{MOB_BAT,0.02f},{MOB_BRUTE,0.01f} };
    static const C D11[] = { {MOB_BAT,1},{MOB_BRUTE,0.2f} };
    static const C D12[] = { {MOB_BAT,1},{MOB_BRUTE,1},{MOB_SPINNER,0.2f} };
    static const C D13[] = { {MOB_BAT,1},{MOB_BRUTE,3},{MOB_SHAMAN,1},{MOB_SPINNER,1},{MOB_ELEMENTAL,0.02f} };
    static const C D14[] = { {MOB_BAT,1},{MOB_BRUTE,3},{MOB_SHAMAN,1},{MOB_SPINNER,4},{MOB_ELEMENTAL,0.02f},{MOB_MONK,0.01f} };
    static const C D16[] = { {MOB_ELEMENTAL,1},{MOB_WARLOCK,1},{MOB_MONK,0.2f} };
    static const C D17[] = { {MOB_ELEMENTAL,1},{MOB_MONK,1},{MOB_WARLOCK,1},{MOB_GHOUL,0.5f} };
    static const C D18[] = { {MOB_ELEMENTAL,1},{MOB_MONK,2},{MOB_GOLEM,1},{MOB_WARLOCK,1},{MOB_GHOUL,0.7f} };
    static const C D19[] = { {MOB_ELEMENTAL,1},{MOB_MONK,2},{MOB_GOLEM,3},{MOB_WARLOCK,1},{MOB_GHOUL,1},{MOB_SUCCUBUS,0.02f} };
    static const C D22[] = { {MOB_SUCCUBUS,1},{MOB_EYE,1},{MOB_RIPPER,0.3f} };
    static const C D23[] = { {MOB_SUCCUBUS,1},{MOB_EYE,2},{MOB_SCORPIO,1},{MOB_RIPPER,0.5f} };
    static const C D24[] = { {MOB_SUCCUBUS,1},{MOB_EYE,2},{MOB_SCORPIO,3},{MOB_RIPPER,0.7f} };
    static const C D26[] = { {MOB_EYE,1} };
    const C* t; int n;
#define USE(a) { t = a; n = sizeof(a) / sizeof(C); }
    switch (depth) {
    case 1: USE(D1); break;   case 2: USE(D2); break;   case 3: USE(D3); break;   case 4: USE(D4); break;
    case 6: USE(D6); break;   case 7: USE(D7); break;   case 8: USE(D8); break;   case 9: USE(D9); break;
    case 11: USE(D11); break; case 12: USE(D12); break; case 13: USE(D13); break; case 14: USE(D14); break;
    case 16: USE(D16); break; case 17: USE(D17); break; case 18: USE(D18); break; case 19: USE(D19); break;
    case 22: USE(D22); break; case 23: USE(D23); break; case 24: USE(D24); break;
    default: USE(D26); break;
    }
#undef USE
    float sum = 0;
    for (int i = 0; i < n; i++) sum += t[i].c;
    float v = Random::Float(sum);
    for (int i = 0; i < n; i++) {
        if (v < t[i].c) return t[i].t;
        v -= t[i].c;
    }
    return t[0].t;
}
