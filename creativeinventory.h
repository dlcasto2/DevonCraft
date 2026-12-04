#ifndef CREATIVEINVENTORY_H
#define CREATIVEINVENTORY_H

#include "playerinventory.h"

enum class CreativeTab : uint8_t { ALL, BUILD, NATURE, REDSTONE, GEAR, FOOD, MATERIALS, COUNT };

const char *creativeTabName(CreativeTab tab);
int creativeCatalogSize(CreativeTab tab);
ItemStack creativeCatalogItem(CreativeTab tab, int index);

// The grid wraps by row/column and never lands in the blank tail of a page.
int creativeGridStep(int index, int count, int columns, int dx, int dy);

// One latched bit per physical key, rather than a global "any key held"
// lock. Movement keys alone can repeat, after their own initial delay.
class CreativeKeyTracker
{
public:
    void reset(uint32_t held);
    uint32_t update(uint32_t held, uint32_t movement_mask, uint32_t ticks, uint32_t tick_rate);

private:
    uint32_t previous = 0, repeat_key = 0, last_move = 0, delay = 0;
};

enum class CreativeGiveResult { OK, STORAGE_FULL, INVALID };
// Give an item to a hotbar slot, safely stowing a different old stack first.
CreativeGiveResult creativeGive(PlayerInventory &inventory, ItemStack item, int target, bool full);
// Merge matching stacks or swap different items; no detached item cursor.
void creativeMove(PlayerInventory &inventory, int source, int target);

#endif
