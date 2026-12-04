#include "creativeinventory.h"

#include <algorithm>

#include "trees.h"

namespace {
struct SpecialBlock { BLOCK_WDATA block; CreativeTab tab; };
constexpr SpecialBlock special[] = {
    {BLOCK_TORCH, CreativeTab::BUILD},
    {BLOCK_FLOWER, CreativeTab::NATURE},
    {getBLOCKWDATA(BLOCK_FLOWER, 1), CreativeTab::NATURE},
    {getBLOCKWDATA(BLOCK_FLOWER, FLOWER_DEAD_BUSH), CreativeTab::NATURE},
    {BLOCK_SPIDERWEB, CreativeTab::NATURE},
    {BLOCK_CAKE, CreativeTab::FOOD},
    {BLOCK_MUSHROOM, CreativeTab::NATURE},
    {getBLOCKWDATA(BLOCK_MUSHROOM, 1), CreativeTab::NATURE},
    {BLOCK_DOOR, CreativeTab::BUILD},
    {getBLOCKWDATA(BLOCK_WATER, RANGE_WATER), CreativeTab::NATURE},
    {getBLOCKWDATA(BLOCK_LAVA, RANGE_LAVA), CreativeTab::NATURE},
    {BLOCK_WHEAT, CreativeTab::NATURE},
    {getBLOCKWDATA(BLOCK_SAPLING, static_cast<uint8_t>(TreeKind::OAK)), CreativeTab::NATURE},
    {getBLOCKWDATA(BLOCK_SAPLING, static_cast<uint8_t>(TreeKind::SPRUCE)), CreativeTab::NATURE},
    {getBLOCKWDATA(BLOCK_SAPLING, static_cast<uint8_t>(TreeKind::BIRCH)), CreativeTab::NATURE},
    {BLOCK_REDSTONE_LAMP, CreativeTab::REDSTONE},
    {BLOCK_REDSTONE_SWITCH, CreativeTab::REDSTONE},
    {BLOCK_REDSTONE_WIRE, CreativeTab::REDSTONE},
    {BLOCK_REDSTONE_TORCH, CreativeTab::REDSTONE},
    {BLOCK_PRESSURE_PLATE, CreativeTab::REDSTONE},
    {BLOCK_BED, CreativeTab::BUILD}
};
CreativeTab normalTab(BLOCK block)
{
    switch(block)
    {
    case BLOCK_DIRT: case BLOCK_GRASS: case BLOCK_SAND: case BLOCK_CACTUS:
    case BLOCK_WOOD: case BLOCK_LEAVES: case BLOCK_PUMPKIN:
    case BLOCK_SNOWY_GRASS: case BLOCK_SNOW: case BLOCK_ICE:
    case BLOCK_SPRUCE_LOG: case BLOCK_BIRCH_LOG: case BLOCK_SPRUCE_LEAVES:
    case BLOCK_BIRCH_LEAVES:
        return CreativeTab::NATURE;
    case BLOCK_REDSTONE_ORE: case BLOCK_TNT:
        return CreativeTab::REDSTONE;
    default:
        return CreativeTab::BUILD;
    }
}
CreativeTab regularItemTab(ItemId id)
{
    const ItemDef &def = itemDef(id);
    if(def.food_hunger)
        return CreativeTab::FOOD;
    if(def.tool != ToolKind::NONE || id == ITEM_BUCKET || id == ITEM_WATER_BUCKET || id == ITEM_SNOWBALL || id == ITEM_ARROW)
        return CreativeTab::GEAR;
    return id == ITEM_REDSTONE_DUST ? CreativeTab::REDSTONE : CreativeTab::MATERIALS;
}

constexpr int tab_count = static_cast<int>(CreativeTab::COUNT);
constexpr int max_entries = BLOCK_NORMAL_LAST + sizeof(special) / sizeof(*special) + ITEM_LAST - FIRST_ITEM + 1;
constexpr const char *tab_names[] = {"All", "Build", "Nature", "Redstone", "Gear", "Food", "Materials"};
static_assert(sizeof(tab_names) / sizeof(*tab_names) == tab_count, "Missing creative tab label");

struct Catalog
{
    ItemStack items[max_entries];
    int starts[tab_count] = {};
    int counts[tab_count] = {};

    Catalog()
    {
        int total = 0;
        for(int t = 1; t < tab_count; ++t)
        {
            starts[t] = total;
            const CreativeTab tab = static_cast<CreativeTab>(t);
            for(int b = 1; b <= BLOCK_NORMAL_LAST; ++b)
                if(normalTab(static_cast<BLOCK>(b)) == tab)
                    items[total++] = ItemStack::ofBlock(static_cast<BLOCK>(b));
            for(const SpecialBlock &entry : special)
                if(entry.tab == tab)
                    items[total++] = ItemStack::ofBlock(entry.block);
            for(ItemId id = FIRST_ITEM; id <= ITEM_LAST; ++id)
                if(itemDef(id).max_stack && regularItemTab(id) == tab)
                    items[total++] = ItemStack(id, 1);
            counts[t] = total - starts[t];
        }
        counts[0] = total;
    }
};

const Catalog &catalog()
{
    static const Catalog entries;
    return entries;
}

bool validSlot(int i) { return i >= 0 && i < PlayerInventory::SLOTS; }

bool stowInStorage(PlayerInventory &inventory, ItemStack item)
{
    for(int i = PlayerInventory::HOTBAR; i < PlayerInventory::SLOTS && !item.empty(); ++i)
    {
        ItemStack &s = inventory.slots[i];
        if(s.empty() || !s.stacksWith(item))
            continue;
        const int room = static_cast<int>(itemDef(s.id).max_stack) - s.count;
        if(room <= 0)
            continue;
        const int moved = std::min<int>(room, item.count);
        s.count += moved;
        item.count -= moved;
    }
    if(item.empty())
        return true;
    for(int i = PlayerInventory::HOTBAR; i < PlayerInventory::SLOTS; ++i)
        if(inventory.slots[i].empty())
        {
            inventory.slots[i] = item;
            return true;
        }
    return false;
}
} // namespace

const char *creativeTabName(CreativeTab tab)
{
    const int t = static_cast<int>(tab);
    return t < tab_count ? tab_names[t] : "";
}

int creativeCatalogSize(CreativeTab tab)
{
    const int t = static_cast<int>(tab);
    return t < tab_count ? catalog().counts[t] : 0;
}

ItemStack creativeCatalogItem(CreativeTab tab, int index)
{
    if(index < 0 || index >= creativeCatalogSize(tab))
        return ItemStack();
    return catalog().items[catalog().starts[static_cast<int>(tab)] + index];
}

int creativeGridStep(int index, int count, int columns, int dx, int dy)
{
    if(count <= 0 || columns <= 0)
        return 0;
    index = std::max(0, std::min(index, count - 1));
    const int row = index / columns, col = index % columns;
    if(dy)
    {
        const int rows = (count + columns - 1) / columns;
        const int next_row = (row + rows + (dy < 0 ? -1 : 1)) % rows;
        return std::min(next_row * columns + col, count - 1);
    }
    if(dx)
    {
        const int row_width = std::min(columns, count - row * columns);
        return row * columns + (col + row_width + (dx < 0 ? -1 : 1)) % row_width;
    }
    return index;
}

void CreativeKeyTracker::reset(uint32_t held)
{
    previous = held;
    repeat_key = last_move = delay = 0;
}

uint32_t CreativeKeyTracker::update(uint32_t held, uint32_t movement_mask, uint32_t ticks, uint32_t tick_rate)
{
    const uint32_t pressed = held & ~previous;
    previous = held;
    const uint32_t new_motion = pressed & movement_mask;
    if(new_motion)
    {
        // The first eight bits are physical directions; keypad bits come
        // before arrow bits so a numeric press takes priority.
        repeat_key = new_motion & (0u - new_motion);
        last_move = ticks;
        delay = std::max<uint32_t>(1, tick_rate * 3 / 10);
        return (pressed & ~movement_mask) | repeat_key;
    }
    if(!(repeat_key & held))
        repeat_key = 0;
    if(repeat_key && ticks - last_move >= delay)
    {
        last_move = ticks;
        delay = std::max<uint32_t>(1, tick_rate / 8);
        return pressed | repeat_key;
    }
    return pressed;
}

CreativeGiveResult creativeGive(PlayerInventory &inventory, ItemStack item, int target, bool full)
{
    if(item.empty() || item.id == BLOCK_AIR || target < 0 || target >= PlayerInventory::HOTBAR)
        return CreativeGiveResult::INVALID;
    const int max = itemDef(item.id).max_stack;
    if(!max)
        return CreativeGiveResult::INVALID;
    ItemStack &old = inventory.slots[target];
    if(!old.empty() && old.id == item.id && old.meta == item.meta)
    {
        old.count = full ? max : std::min(max, old.count + 1);
        return CreativeGiveResult::OK;
    }
    item.count = full ? max : 1;
    if(old.empty())
        old = item;
    else
    {
        PlayerInventory updated = inventory;
        if(!stowInStorage(updated, old))
            return CreativeGiveResult::STORAGE_FULL;
        updated.slots[target] = item;
        inventory = updated;
    }
    return CreativeGiveResult::OK;
}

void creativeMove(PlayerInventory &inventory, int source, int target)
{
    if(!validSlot(source) || !validSlot(target) || source == target)
        return;
    ItemStack &a = inventory.slots[source], &b = inventory.slots[target];
    if(a.empty())
        return;
    if(!b.empty() && a.stacksWith(b))
    {
        const int room = static_cast<int>(itemDef(b.id).max_stack) - b.count;
        if(room > 0)
        {
            const int moved = std::min<int>(room, a.count);
            b.count += moved;
            a.count -= moved;
            if(a.empty())
                a = ItemStack();
        }
        return;
    }
    std::swap(a, b);
}
