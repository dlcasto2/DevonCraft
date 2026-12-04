#ifndef BLOCKLISTTASK_H
#define BLOCKLISTTASK_H

#include "task.h"
#include "creativeinventory.h"

class BlockListTask : public Task
{
public:
    void makeCurrent() override;
    void render() override;
    void logic() override;

    // Save versions 1–8 serialize this legacy picker cursor. New menu state
    // stays transient so the world-save layout and older builds remain compatible.
    int current_selection = 0;

private:
    static constexpr int columns = PlayerInventory::HOTBAR, rows = 6, page_size = columns * rows;

    CreativeTab tab = CreativeTab::ALL;
    int page = 0, cursor = 0, inv_cursor = 27, move_source = -1;
    bool storage = false, redraw = true;
    const char *notice = nullptr;
    CreativeKeyTracker keys;

    int pageCount() const;
    int pageEntries() const;
    int inventorySlot(int position) const;
    void changeTab(int delta);
    void changePage(int delta);
};

extern BlockListTask block_list_task;

#endif
