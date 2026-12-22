PDungeon - Pixel Dungeon for Nokia N8 (Qt 4.7.4, Symbian Anna)
Based on Pixel Dungeon by Oleg Dolya (watabou) - GPLv3. Sprites from the original game.

M1 (this version): random floors, walking, fog of war, stairs
  - every floor is random, made with the original rules (rooms, tunnels,
    water and grass patches, burned/striped/study/bridge/fissure rooms,
    hidden doors and traps from floor 2, water/grass/chasm "feelings")
  - 5 tile sets: sewers 1-5, prison 6-10, caves 11-15, city 16-20, halls 21-25
  - tap a known floor cell: the hero finds the way there
  - fog of war like the original (view 8 cells, seen places stay dim)
  - doors open when you walk in and close behind you
  - walk onto the down stairs = next floor; the up stairs = back up
    (floors you left are kept)
  - tap the hero = search the 8 cells around (finds hidden doors/traps)
  - drag to scroll the view, red button top-right = quit
  - top bar: fps + ms per frame for each part (water, floor, fog, text, logic)
    and steps per second; tap the top bar to switch test mode:
      0 = smooth fog + flowing water, 1 = hard-edged fog, 2 = hard fog + still water

M1+ (DCSS ideas, added on top of M1):
  - "สำรวจ" button (or key O): the hero walks by himself to the nearest
    place not seen yet, again and again, until the floor is done. Walks around
    visible traps, never takes the stairs. Tap anywhere (or "หยุด") to stop.
    In M2 it will also stop when a monster comes into view.
  - "บันได" button (or key G / >): walk to the down stairs and go down
    (grey = stairs not found yet)
  - hand-made vault rooms (src/level.cpp, VAULTS[]): shrine, fountain, pool,
    library, treasury (hidden door), garden, colonnade, cross, pillars,
    embers. About half the floors get one; the floor-start message says
    "รู้สึกว่ามีห้องพิเศษซ่อนอยู่". Pedestals are empty until items (M3).
    New layouts: add a line to VAULTS[] (characters explained above it).

Build: double-click C:\N8\build_pd.bat  -> C:\N8\SIS\PDungeon.sis
Log:   C:\N8\PDungeon\build.log

src/main.cpp        start, full screen landscape
src/gameview.*      screen, input, drawing, camera, stairs, search
src/level.*         floor generation (RegularLevel/Room/painters/Patch)
src/fov.*           field of view (ShadowCaster)
src/pathfinder.*    walking path
src/terrain.*       terrain ids/flags (same numbers as Terrain.java)
src/sheet.*         sprite sheets (scaled x2 once, nearest pixel) + animations
src/rng.*           random numbers
assets/             png from the original game

M2 (monsters + combat) - version 0.2.0
- Floors 1-4 monsters from the original: sewer rat, gnoll, sewer crab
  (same HP/attack/defence/damage numbers as Pixel Dungeon).
- Turns: every step = 1 turn, search/wait = 2 turns, then monsters act.
- Monsters sleep (z), notice you (!), wander, hunt you, open doors.
- Noise: fighting is loud (radius 4), doors and water make noise (2).
  Sleeping monsters nearby may wake up (?) and come to look.
- Tap a monster you can see = walk to it and hit it once.
- "Fight" button (key Tab) = keep hitting the nearest enemy; stops when
  none are left or HP is below 1/3.
- Explore / stairs stop when a monster comes into view.
- HP bar, level, EXP at the top. Level up: +5 HP, +1 attack/defence.
- HP comes back 1 per 10 turns. Tap the hero to rest/search.
- A new wandering monster arrives every 50 turns if the floor is empty-ish.
- Death screen says where and what killed you. Tap to start again.

M3a (items on the floor + backpack) - version 0.3.0
- Each floor has 3+ items (gold, healing potion, rations for now).
- Tap an item to walk there and pick it up. Tap the hero on an item = pick up.
- Auto-explore picks up items it sees on the way (like DCSS).
- Gnolls may drop gold, crabs mystery meat.
- "Bag" button (key I): 20 slots, equipped weapon/armor on the left,
  tap a slot for details; Drink/Eat and Drop buttons.
- Gold is shown in the top bar.
- Potion colours are shuffled every game; names are always known.

M3b (0.3.1) - weapons, armor, potions, scrolls
  Weapons (11, tier 1-5) and armor (5): need strength; too heavy = miss more,
  attack slower, dodge less. Found ones may be +1..+3 or -1..-3 and cursed;
  level shows as "?" until worn or identified. Cursed gear cannot be removed.
  Potions (12) and scrolls (12) show their real names; colours/runes change
  every game. Gas/fire/frost potions: use "ปา" (throw) in the backpack, then
  tap a cell. Identify / Upgrade: read, then tap a weapon or armor.
  Each floor may have an extra Strength potion (2 in 5) and Upgrade scroll (3 in 4).
  Not yet: Recharging, Mirror Image, Enchantment (no wands/allies yet).

M3c (0.3.2) - hunger, plants, dew, pedestals, shop
  Hunger: hungry after 260 turns, starving at 360 (no regeneration, may lose HP).
  One food item per floor (ration or pasty). Mystery meat may burn, numb legs,
  poison or slow you.
  Tall grass: 1 in 6 dewdrop (heals), 1 in 18 seed. Dew vial on floors 1-3:
  stores dew when HP is full; drink to heal; a FULL vial revives you once.
  Seeds (7): "ปลูก" plants on your cell, "ปา" plants where it lands. Whoever
  steps on it sets it off (auto paths avoid known plants).
  Vault / study pedestals hold a prize.
  Bazaar: a shop room on floor 2, 3 or 4. Walk onto goods to see the price,
  tap yourself to buy. Inside the shop the backpack has a "ขาย" (sell) button.

M4 (0.4.0) - save/load, races, traits, skills (DCSS), bones
  Save: the game saves every 100 turns, on every new floor and on "Quit".
  Opening the game again continues the run. Death deletes the save (permadeath).
  New run: pick a race (Human / Dwarf / Elf / Halfling), then 1 of 3 random
  traits (Rogue Legacy style).
  Skills like DCSS: "สกิล" button (key M). 8 skills: fighting, blades,
  axes/maces, polearms/staves, unarmed, armour, dodging, stealth.
  EXP flows into the skills being trained. Tap a skill: off -> train -> focus (x2).
  Auto training (on by default) shares EXP by what you really used lately.
  Each race learns some skills faster ("ถนัด +2") and some slower.
  Bones: when you die, one of your things waits on that floor for your next hero.

M5a (0.5.0) - the full bestiary, floors 1-26
  14 new monsters from the original game, each on its own floors:
  skeleton (bones blast when it dies), thief (steals 1 thing and runs - kill it
  to get it back), swarm of flies (splits when hit), gnoll shaman (lightning,
  worse in water), vampire bat (drinks blood, hit and run), gnoll brute (mad
  when badly hurt), cave spinner (poison), fire elemental (sets you on fire),
  dwarf monk (knocks your weapon away), dwarf warlock (shadow bolt),
  golem, succubus (charm = dazed), evil eye (beam), scorpio (spit, numb legs).
  Boss floors (5/10/15/20/25) have the normal monsters until the bosses (M5b).

M5b (0.5.1) - the five bosses
  Floors 5/10/15/20/25 hold only a boss; the stairs down stay sealed until it dies.
  5 Goo (heals in water, pumps up for a crushing blow), 10 Tengu (throws darts,
  blinks away when hit), 15 DM-300 (toxic gas, repairs itself), 20 Dwarf King
  (summons undead), 25 Yog-Dzewa (does not move; two fists shield it, spawns
  larvae). Bosses drop upgrade scrolls / strength potions.
  Take the stairs of floor 26 to win. Old saves from M5a still load.

TEST MODE (this build): in the "สกิล" screen a red "โหมดเทสต์" button (top left)
  opens a panel: jump floors +1/+5/-1/-5, level +5 with full HP, good gear,
  god mode, kill every monster on the floor. It is on while PDungeon.pro has
  the line "DEFINES += TESTMODE" - delete that line for real play.
