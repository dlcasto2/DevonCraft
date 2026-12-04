#include "doctest.h"
#include "creativeinventory.h"
#include "item_icons.h"
#include "trees.h"

#include <set>
#include <utility>

namespace {
using CatalogIds = std::set<std::pair<ItemId, uint16_t>>;
CatalogIds catalogIds(CreativeTab tab)
{
    CatalogIds ids;
    for(int i = 0; i < creativeCatalogSize(tab); ++i)
    {
        const auto item = creativeCatalogItem(tab, i);
        CHECK(item.count == 1);
        CHECK(item.id != BLOCK_AIR);
        CHECK(ids.emplace(item.id, item.meta).second);
    }
    return ids;
}
}

TEST_CASE("creative inventory includes every registered item and block, with visible non-block icons")
{
    const auto all = catalogIds(CreativeTab::ALL);
    CatalogIds categorized;
    for(int t = 1; t < static_cast<int>(CreativeTab::COUNT); ++t)
    {
        const auto tab = static_cast<CreativeTab>(t);
        CHECK(creativeCatalogSize(tab) > 0);
        for(const auto &entry : catalogIds(tab))
            CHECK(categorized.insert(entry).second);
    }
    CHECK(all == categorized);
    CHECK(all.size() == 122);
    for(int block = 1; block <= BLOCK_NORMAL_LAST; ++block)
        CHECK(all.count({static_cast<ItemId>(block), 0}) == 1);
    for(int block = BLOCK_SPECIAL_START; block <= BLOCK_SPECIAL_LAST; ++block)
    {
        if(block > BLOCK_SAPLING && block < BLOCK_REDSTONE_LAMP)
            continue;
        const uint16_t data = block == BLOCK_WATER ? RANGE_WATER : block == BLOCK_LAVA ? RANGE_LAVA : 0;
        CHECK(all.count({static_cast<ItemId>(block), data}) == 1);
    }
    CHECK(all.count({BLOCK_FLOWER, 1}) == 1);
    CHECK(all.count({BLOCK_FLOWER, FLOWER_DEAD_BUSH}) == 1);
    CHECK(all.count({BLOCK_MUSHROOM, 1}) == 1);
    CHECK(all.count({BLOCK_SAPLING, static_cast<uint16_t>(TreeKind::SPRUCE)}) == 1);
    CHECK(all.count({BLOCK_SAPLING, static_cast<uint16_t>(TreeKind::BIRCH)}) == 1);
    for(ItemId id = FIRST_ITEM; id <= ITEM_LAST; ++id)
    {
        const bool exists = itemDef(id).max_stack > 0;
        CHECK(all.count({id, 0}) == (exists ? 1 : 0));
        if(exists)
        {
            int u = 0, v = 0;
            CHECK(itemIconUV(id, u, v));
        }
    }
    CHECK(creativeCatalogItem(CreativeTab::ALL, -1).empty());
    CHECK(creativeCatalogItem(CreativeTab::ALL, static_cast<int>(all.size())).empty());
    CHECK(creativeCatalogSize(CreativeTab::COUNT) == 0);
}

TEST_CASE("creative grid never highlights blank slots on a short page")
{
    CHECK(creativeGridStep(8, 12, 9, 0, 1) == 11);
    CHECK(creativeGridStep(11, 12, 9, 1, 0) == 9);
    CHECK(creativeGridStep(9, 12, 9, -1, 0) == 11);
    CHECK(creativeGridStep(11, 12, 9, 0, 1) == 2);
    CHECK(creativeGridStep(0, 0, 9, 1, 0) == 0);
    CHECK(creativeGridStep(35, 36, 9, 0, 1) == 8);
}

TEST_CASE("creative copies respect stack limits and preserve metadata")
{
    PlayerInventory inventory;
    auto water = ItemStack::ofBlock(getBLOCKWDATA(BLOCK_WATER, RANGE_WATER));
    REQUIRE(creativeGive(inventory, water, 0, true) == CreativeGiveResult::OK);
    CHECK(inventory.slots[0].count == 64);
    CHECK(inventory.slots[0].toBlock() == water.toBlock());
    REQUIRE(creativeGive(inventory, ItemStack(ITEM_BUCKET, 1), 1, true) == CreativeGiveResult::OK);
    CHECK(inventory.slots[1].count == 16);
    REQUIRE(creativeGive(inventory, ItemStack(ITEM_BOW, 1), 2, true) == CreativeGiveResult::OK);
    CHECK(inventory.slots[2].count == 1);
    CHECK(inventory.slots[2].meta == 0);
    REQUIRE(creativeGive(inventory, ItemStack(ITEM_APPLE, 1), 3, false) == CreativeGiveResult::OK);
    CHECK(inventory.slots[3].count == 1);
    REQUIRE(creativeGive(inventory, ItemStack(ITEM_APPLE, 1), 3, false) == CreativeGiveResult::OK);
    CHECK(inventory.slots[3].count == 2);
    CHECK(creativeGive(inventory, ItemStack(ITEM_APPLE, 1), PlayerInventory::HOTBAR, true) == CreativeGiveResult::INVALID);
}

TEST_CASE("giving an item safely stows overwritten equipment or fails atomically")
{
    PlayerInventory inventory;
    inventory.slots[0] = ItemStack(ITEM_BOW, 1, 71);
    REQUIRE(creativeGive(inventory, ItemStack(ITEM_APPLE, 1), 0, true) == CreativeGiveResult::OK);
    CHECK(inventory.slots[9].id == ITEM_BOW);
    CHECK(inventory.slots[9].meta == 71);
    for(int i = 9; i < PlayerInventory::SLOTS; ++i)
        inventory.slots[i] = ItemStack(ITEM_APPLE, 64);
    inventory.slots[9].count = 63;
    CHECK(creativeGive(inventory, ItemStack(ITEM_BUCKET, 1), 0, true) == CreativeGiveResult::STORAGE_FULL);
    CHECK(inventory.slots[0].id == ITEM_APPLE);
    CHECK(inventory.slots[0].count == 64);
    CHECK(inventory.slots[9].count == 63);
}

TEST_CASE("creative storage merges, swaps and moves whole stacks without losing them")
{
    PlayerInventory inventory;
    inventory.slots[9] = ItemStack(ITEM_APPLE, 12);
    inventory.slots[0] = ItemStack(ITEM_APPLE, 60);
    creativeMove(inventory, 9, 0);
    CHECK(inventory.slots[0].count == 64);
    CHECK(inventory.slots[9].count == 8);
    inventory.slots[1] = ItemStack(ITEM_BOW, 1, 13);
    creativeMove(inventory, 1, 9);
    CHECK(inventory.slots[9].id == ITEM_BOW);
    CHECK(inventory.slots[9].meta == 13);
    CHECK(inventory.slots[1].count == 8);
    creativeMove(inventory, 9, 35);
    CHECK(inventory.slots[9].empty());
    CHECK(inventory.slots[35].meta == 13);
    creativeMove(inventory, 35, 36);
    CHECK(inventory.slots[35].meta == 13);
}

TEST_CASE("creative keypad edges work with the opener or another key still held")
{
    CreativeKeyTracker keys;
    constexpr uint32_t up = 1, right = 2, left = 4, down = 8, arrow_up = 16;
    constexpr uint32_t nav = 255, open = 512, give = 4096;
    keys.reset(open | arrow_up);
    CHECK(keys.update(open | arrow_up, nav, 0, 1000) == 0);
    CHECK(keys.update(open | arrow_up | right, nav, 1, 1000) == right);
    // Switch directly to a different number without requiring an idle frame.
    CHECK(keys.update(open | arrow_up | down, nav, 2, 1000) == down);
    CHECK(keys.update(open | arrow_up | down | left, nav, 3, 1000) == left);
    CHECK(keys.update(open | arrow_up | up, nav, 4, 1000) == up);
    CHECK(keys.update(open | arrow_up | up | give, nav, 5, 1000) == give);
    CHECK(keys.update(open | arrow_up | give, nav, 7, 1000) == 0);
    CHECK(keys.update(0, nav, 8, 1000) == 0);
    CHECK(keys.update(open, nav, 9, 1000) == open);
}

TEST_CASE("only creative movement repeats and the delay survives timer rollover")
{
    CreativeKeyTracker keys;
    constexpr uint32_t dir = 1, nav = 255, give = 4096;
    const uint32_t start = UINT32_MAX - 100;
    CHECK(keys.update(dir | give, nav, start, 1000) == (dir | give));
    CHECK(keys.update(dir | give, nav, start + 299, 1000) == 0);
    CHECK(keys.update(dir | give, nav, start + 300, 1000) == dir);
    CHECK(keys.update(dir | give, nav, start + 424, 1000) == 0);
    CHECK(keys.update(dir | give, nav, start + 425, 1000) == dir);
    CHECK(keys.update(give, nav, start + 700, 1000) == 0);
}
