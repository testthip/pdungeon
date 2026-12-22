# PDungeon - Pixel Dungeon (watabou, GPLv3) rewritten in C++/Qt for Nokia N8
# Symbian Anna, Qt 4.7.4.  MILESTONE M5b: the five bosses.
TARGET = PDungeon
VERSION = 0.5.1
QT += core gui

SOURCES += src/audio.cpp src/subclass.cpp src/npc.cpp src/main.cpp src/rng.cpp src/sheet.cpp src/terrain.cpp src/level.cpp src/fov.cpp src/pathfinder.cpp src/gameview.cpp \
    src/mob.cpp \
    src/combat.cpp \
    src/item.cpp \
    src/inventory.cpp \
    src/effects.cpp \
    src/garden.cpp \
    src/save.cpp \
    src/hero.cpp \
    src/monsters.cpp
HEADERS += src/audio.h src/rng.h src/sheet.h src/terrain.h src/level.h src/fov.h src/pathfinder.h src/gameview.h \
    src/mob.h \
    src/item.h
RESOURCES += pdungeon.qrc

# Sound: Qt Mobility multimedia (QAudioOutput), same as NPlayer.
# If the build complains about it, put a # in front of the next 3 lines: the game builds silent.
DEFINES += PD_SOUND
CONFIG += mobility
MOBILITY += multimedia

symbian {
    TARGET.UID3 = 0xE4E4D0A1
    TARGET.CAPABILITY += ReadUserData WriteUserData
    TARGET.EPOCHEAPSIZE = 0x100000 0x4000000
    TARGET.EPOCSTACKSIZE = 0x14000
    ICON = pdungeon.svg
    DEPLOYMENT.display_name = PDungeon
    vendorinfo = "%{\"PDungeon\"}" ":\"PDungeon\""
    my_deployment.pkg_prerules += vendorinfo
    DEPLOYMENT += my_deployment
}

# TEST MODE: skill screen gets a red test button (jump floors, god mode...).
# Delete the next line for real play.
DEFINES += TESTMODE
