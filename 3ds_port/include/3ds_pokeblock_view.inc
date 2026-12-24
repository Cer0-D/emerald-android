/*
 * The Pokeblock Case for the single screen's menu window (3ds_game_views.h).
 * Included at the end of src/pokeblock.c (under PLATFORM_3DS): it reads that
 * file's own list, menus and messages, which run as always. A battle's case
 * stays the game's own.
 */

#include "3ds_game_views.h"

bool8 CtrMenu_YesNoOpen(void);

bool8 CtrPokeblocks_IsOpen(void)
{
    return (gMain.callback2 == CB2_InitPokeblockMenu || gMain.callback2 == CB2_PokeblockMenu) && sPokeblockMenu != NULL
        && sPokeblockMenu->caseId != PBLOCK_CASE_BATTLE;
}

bool8 CtrPokeblocks_GetView(struct CtrWindowListView *view)
{
    u8 i;

    memset(view, 0, sizeof(*view));
    if (gMain.callback2 != CB2_PokeblockMenu || !CtrPokeblocks_IsOpen() || sPokeblockMenu->itemsNo == 0)
        return FALSE;
    CtrWindowList_Rows(view, sSavedPokeblockData.scrollOffset, sSavedPokeblockData.selectedRow, sPokeblockMenu->itemsNo);
    for (i = 0; i < view->numRows; i++)
    {
        u16 at = view->scroll + i;

        view->values[i][0] = EOS;
        if (at < sPokeblockMenu->itemsNo - 1)
        {
            struct Pokeblock *block = &gSaveBlock1Ptr->pokeblocks[at];

            CtrView_CopyText(view->names[i], gPokeblockNames[block->color], sizeof(view->names[i]));
            view->levels[i] = GetHighestPokeblocksFlavorLevel(block);
        }
        else
            CtrView_CopyText(view->names[i], gText_StowCase, sizeof(view->names[i]));
    }
    if (view->at >= 0)
    {
        struct Pokeblock *block = &gSaveBlock1Ptr->pokeblocks[view->at];

        view->have = GetPokeblocksFeel(block);
        for (i = 0; i < FLAVOR_COUNT; i++)
            view->flavours[i] = GetPokeblockData(block, PBLOCK_SPICY + i);
    }
    if (CtrMenu_YesNoOpen())
        view->state = CTR_WL_YESNO;
    else if (FuncIsActiveTask(Task_HandlePokeblocksSwapInput))
        CtrWindowList_Swap(view, gTasks[FindTaskIdByFunc(Task_HandlePokeblocksSwapInput)].data[2]); // tToSwapId
    else if (FuncIsActiveTask(Task_HandlePokeblockActionsInput))
        view->state = CTR_WL_MENU;
    else if (FuncIsActiveTask(Task_HandlePokeblockMenuInput))
        view->state = CTR_WL_LIST;
    else if (FuncIsActiveTask(Task_FreeDataAndExitPokeblockCase))
        view->state = CTR_WL_BUSY;
    else
    {
        view->state = CTR_WL_MESSAGE;
        view->waiting = FuncIsActiveTask(TossPokeblock);
    }
    if (view->state == CTR_WL_YESNO || view->state == CTR_WL_MESSAGE)
        CtrView_CopyText(view->text, gStringVar4, sizeof(view->text));
    return TRUE;
}
