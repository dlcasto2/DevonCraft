#include "blocklisttask.h"

#include <algorithm>
#include <cstdio>

#include "hotbar.h"
#include "platform_time.h"
#include "uikit.h"
#include "worldtask.h"

BlockListTask block_list_task;

constexpr int BlockListTask::columns, BlockListTask::rows, BlockListTask::page_size;

namespace {
constexpr int panel_w = 210, panel_h = 194;
constexpr int px = (SCREEN_WIDTH - panel_w) / 2, py = (SCREEN_HEIGHT - panel_h) / 2 - 5;
constexpr int gx = (SCREEN_WIDTH - PlayerInventory::HOTBAR * SLOT) / 2;
constexpr int grid_y = py + 38, hotbar_y = py + 161;

enum Key : uint32_t {
    PAD_UP = 1u << 0, PAD_RIGHT = 1u << 1, PAD_LEFT = 1u << 2, PAD_DOWN = 1u << 3,
    ARROW_UP = 1u << 4, ARROW_RIGHT = 1u << 5, ARROW_LEFT = 1u << 6, ARROW_DOWN = 1u << 7,
    ESC = 1u << 8, PERIOD = 1u << 9, TAB = 1u << 10, ZERO = 1u << 11,
    FIVE = 1u << 12, CLICK = 1u << 13, ENTER = 1u << 14,
    MINUS = 1u << 15, PLUS = 1u << 16, SEVEN = 1u << 17, NINE = 1u << 18,
    ONE = 1u << 19, THREE = 1u << 20, DEL = 1u << 21
};
constexpr uint32_t directions = PAD_UP | PAD_RIGHT | PAD_LEFT | PAD_DOWN |
                                ARROW_UP | ARROW_RIGHT | ARROW_LEFT | ARROW_DOWN;

uint32_t readCreativeKeys()
{
    struct Binding { const t_key *key; Key bit; };
    static const Binding bindings[] = {
        {&KEY_NSPIRE_8, PAD_UP}, {&KEY_NSPIRE_6, PAD_RIGHT},
        {&KEY_NSPIRE_4, PAD_LEFT}, {&KEY_NSPIRE_2, PAD_DOWN},
        {&KEY_NSPIRE_UP, ARROW_UP}, {&KEY_NSPIRE_RIGHT, ARROW_RIGHT},
        {&KEY_NSPIRE_LEFT, ARROW_LEFT}, {&KEY_NSPIRE_DOWN, ARROW_DOWN},
        {&KEY_NSPIRE_ESC, ESC}, {&KEY_NSPIRE_PERIOD, PERIOD},
        {&KEY_NSPIRE_TAB, TAB}, {&KEY_NSPIRE_0, ZERO}, {&KEY_NSPIRE_5, FIVE},
        {&KEY_NSPIRE_CLICK, CLICK}, {&KEY_NSPIRE_ENTER, ENTER},
        {&KEY_NSPIRE_MINUS, MINUS}, {&KEY_NSPIRE_PLUS, PLUS},
        {&KEY_NSPIRE_7, SEVEN}, {&KEY_NSPIRE_9, NINE},
        {&KEY_NSPIRE_1, ONE}, {&KEY_NSPIRE_3, THREE}, {&KEY_NSPIRE_DEL, DEL}
    };
    uint32_t held = 0;
    for(const Binding &binding : bindings)
        if(Task::keyPressed(*binding.key))
            held |= binding.bit;
    return held;
}

void outline(TEXTURE &dst, int x, int y, COLOR c)
{
    fillRect(dst, x, y, SLOT, 1, c);
    fillRect(dst, x, y + SLOT - 1, SLOT, 1, c);
    fillRect(dst, x, y, 1, SLOT, c);
    fillRect(dst, x + SLOT - 1, y, 1, SLOT, c);
}

void drawCell(TEXTURE &dst, int x, int y, ItemStack item, bool selected, bool marked, bool catalog_item)
{
    drawSlot(dst, x, y);
    if(selected)
        drawSlotHighlight(dst, x, y);
    if(catalog_item)
        drawItemIcon(dst, x + 1, y + 1, item);
    else
        drawItemStack(dst, x + 1, y + 1, item);
    if(selected)
    {
        // The ordinary slot bevel is light too. Use paired light and dark
        // corners so the focus is distinct against both dark and light icons.
        outline(dst, x, y, ui::TEXT_WHITE);
        fillRect(dst, x + 1, y + 1, 4, 2, ui::DARK_TEXT);
        fillRect(dst, x + 1, y + 1, 2, 4, ui::DARK_TEXT);
        fillRect(dst, x + SLOT - 5, y + SLOT - 3, 4, 2, ui::DARK_TEXT);
        fillRect(dst, x + SLOT - 3, y + SLOT - 5, 2, 4, ui::DARK_TEXT);
    }
    if(marked)
        fillRect(dst, x + SLOT - 5, y + 1, 4, 4, ui::YELLOW);
}
} // namespace

int BlockListTask::pageCount() const
{
    return std::max(1, (creativeCatalogSize(tab) + page_size - 1) / page_size);
}

int BlockListTask::pageEntries() const
{
    return std::max(0, std::min(page_size, creativeCatalogSize(tab) - page * page_size));
}

int BlockListTask::inventorySlot(int position) const
{
    return position < PlayerInventory::SLOTS - columns ? position + columns : position - (PlayerInventory::SLOTS - columns);
}

void BlockListTask::changeTab(int delta)
{
    const int n = static_cast<int>(CreativeTab::COUNT);
    tab = static_cast<CreativeTab>((static_cast<int>(tab) + n + delta) % n);
    page = cursor = 0;
}

void BlockListTask::changePage(int delta)
{
    const int n = pageCount();
    page = (page + n + delta) % n;
    cursor = std::max(0, std::min(cursor, pageEntries() - 1));
}

void BlockListTask::makeCurrent()
{
    if(!background_saved)
        saveBackground();

    storage = false;
    redraw = true;
    move_source = -1;
    inv_cursor = PlayerInventory::SLOTS - columns + player_inventory.selected;
    notice = nullptr;
    // Period is typically still held while opening the menu. Suppress that
    // key's edge but don't block any other button until it is released.
    keys.reset(readCreativeKeys());
    Task::makeCurrent();
}

void BlockListTask::render()
{
    // The world is paused and the background stays fixed. Redraw only
    // after input so icon rendering doesn't delay keypad polling.
    if(!redraw)
        return;
    redraw = false;
    TEXTURE &dst = *screen;
    drawBackground();
    darkenRect(dst, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    drawPanel(dst, px, py, panel_w, panel_h);
    drawPixelText(dst, "Creative Inventory", px + 9, py + 7, ui::DARK_TEXT, false);

    const int selected_slot = player_inventory.selected;
    ItemStack selected_item;

    if(storage)
    {
        drawPixelText(dst, "Player Storage", gx, py + 23, ui::DARK_TEXT, false);
        const int storage_size = PlayerInventory::SLOTS - columns;
        for(int p = 0; p < storage_size; ++p)
        {
            const int x = gx + p % columns * SLOT, y = grid_y + p / columns * SLOT;
            const int id = inventorySlot(p);
            drawCell(dst, x, y, player_inventory.slots[id], inv_cursor == p, move_source == id, false);
        }
        selected_item = player_inventory.slots[inventorySlot(inv_cursor)];
    }
    else
    {
        char heading[40];
        std::snprintf(heading, sizeof(heading), "%s  %d/%d  (%d items)",
                      creativeTabName(tab), page + 1, pageCount(), creativeCatalogSize(tab));
        drawPixelText(dst, heading, gx, py + 23, ui::DARK_TEXT, false);
        const int first = page * page_size;
        for(int i = 0; i < page_size; ++i)
        {
            const int x = gx + i % columns * SLOT, y = grid_y + i / columns * SLOT;
            const ItemStack item = creativeCatalogItem(tab, first + i);
            drawCell(dst, x, y, item, i == cursor && !item.empty(), false, true);
            if(i == cursor)
                selected_item = item;
        }
    }

    const char *label = notice ? notice :
        selected_item.id == BLOCK_BEDROCK && !selected_item.empty() ? "Bedrock (cannot break)" :
        selected_item.empty() ? "Empty slot" : itemName(selected_item);
    drawPixelText(dst, label, gx, py + 148, ui::DARK_TEXT, false);
    for(int i = 0; i < columns; ++i)
    {
        const bool hover = storage && inventorySlot(inv_cursor) == i;
        drawCell(dst, gx + i * SLOT, hotbar_y, player_inventory.slots[i], hover, move_source == i, false);
        if(i == selected_slot)
            fillRect(dst, gx + i * SLOT + 3, hotbar_y + SLOT + 2, SLOT - 6, 2, ui::DARK_TEXT);
    }

    if(storage)
    {
        drawPixelTextCenter(dst, "8426 move   5 mark/move   Del clear",
                           SCREEN_WIDTH / 2, py + panel_h + 4, ui::TEXT);
        drawPixelTextCenter(dst, "Tab/0 catalog   . close",
                           SCREEN_WIDTH / 2, py + panel_h + 14, ui::TEXT);
    }
    else
    {
        drawPixelTextCenter(dst, "+/- tabs   7/9 pages   1/3 hotbar   Tab/0 storage",
                           SCREEN_WIDTH / 2, py + panel_h + 4, ui::TEXT);
        drawPixelTextCenter(dst, "8426 move   5 full stack   Enter one   . close",
                           SCREEN_WIDTH / 2, py + panel_h + 14, ui::TEXT);
    }
}

void BlockListTask::logic()
{
    const uint32_t held = readCreativeKeys();
    const uint32_t action = keys.update(held, directions, platformTicks(), platformTickRate());
    if(!action)
        return;
    redraw = true;

    const bool close = action & (ESC | PERIOD);
    const bool toggle = action & (TAB | ZERO);
    const bool left = action & (PAD_LEFT | ARROW_LEFT), right = action & (PAD_RIGHT | ARROW_RIGHT);
    const bool up = action & (PAD_UP | ARROW_UP), down = action & (PAD_DOWN | ARROW_DOWN);
    const bool confirm = action & (FIVE | CLICK), single = action & ENTER;
    const bool previous_tab = action & MINUS, next_tab = action & PLUS;
    const bool previous_page = action & SEVEN, next_page = action & NINE;
    const bool previous_slot = action & ONE, next_slot = action & THREE;
    const bool clear = action & DEL;
    notice = nullptr;
    if(close)
    {
        move_source = -1;
        key_held_down = true; // Do not immediately reopen or quit the world.
        world_task.makeCurrent();
    }
    else if(toggle)
    {
        storage = !storage;
        move_source = -1;
    }
    else if(left || right || up || down)
    {
        const int dx = right ? 1 : left ? -1 : 0, dy = down ? 1 : up ? -1 : 0;
        if(storage)
            inv_cursor = creativeGridStep(inv_cursor, PlayerInventory::SLOTS, columns, dx, dy);
        else
            cursor = creativeGridStep(cursor, pageEntries(), columns, dx, dy);
    }
    else if(previous_slot || next_slot)
    {
        if(previous_slot) hotbarPrev(); else hotbarNext();
    }
    else if(storage)
    {
        const int id = inventorySlot(inv_cursor);
        if(clear)
        {
            player_inventory.slots[id] = ItemStack();
            if(move_source == id)
                move_source = -1;
            notice = "Slot cleared";
        }
        else if(confirm || single)
        {
            if(move_source >= 0)
            {
                creativeMove(player_inventory, move_source, id);
                move_source = -1;
            }
            else if(!player_inventory.slots[id].empty())
            {
                move_source = id;
                notice = "Pick a destination";
            }
        }
    }
    else if(previous_tab || next_tab)
        changeTab(next_tab ? 1 : -1);
    else if(previous_page || next_page)
        changePage(next_page ? 1 : -1);
    else if(confirm || single)
    {
        const auto result = creativeGive(player_inventory, creativeCatalogItem(tab, page * page_size + cursor),
                                         player_inventory.selected, !single);
        if(result == CreativeGiveResult::STORAGE_FULL)
            notice = "Storage full: clear a slot";
    }
}
