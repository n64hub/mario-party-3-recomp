// The party items' numbers (patches/party_items.c).
#ifndef PARTY_ITEMS_H
#define PARTY_ITEMS_H

#include "patches.h"

// After the game's own, 0 to 18, and its bags' pictures, 19 and 20. src/game/party_items.cpp and tools/item_icons.py have
// the same order. A saved match holds these numbers: one keeps its item, and a new one goes at the end.
enum {
    ITEM_DASH_MUSHROOM = 40,
    ITEM_GOLD_FLOWER,
    ITEM_WARP_PIPE,
    ITEM_SUPER_WARP_BLOCK,
    ITEM_CUSTOM_DICE_BLOCK,
    PARTY_ITEMS_END,
};
#define PARTY_ITEMS_FIRST ITEM_DASH_MUSHROOM
#define PARTY_ITEMS (PARTY_ITEMS_END - PARTY_ITEMS_FIRST)

#endif
