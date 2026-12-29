/*
 * The wireless lists for the single screen's menu window
 * (3ds_game_views.h): the groups to join, the members a leader waits for and
 * the Union Room's TRADING BOARD. Included at the end of src/union_room.c
 * (under PLATFORM_3DS): it reads that file's own state. The game goes on with
 * the link as always, on the field, which the top screen holds meanwhile.
 */

bool8 CtrMenu_YesNoOpen(void);

bool8 CtrGroup_IsOpen(void)
{
    return CtrUp_Is(&sCtrGroup, gMain.vblankCounter1) && gMain.callback2 == CB2_Overworld;
}

static void CtrGroup_Row(struct CtrGroupRow *row, struct RfuPlayer *player)
{
    u8 name[30];

    CopyAndTranslatePlayerName(name, player);
    CtrView_CopyText(row->name, name, sizeof(row->name));
    row->id = ReadAsU16(player->rfu.data.compatibility.playerTrainerId);
    row->busy = player->rfu.data.startedActivity;
}

static void CtrGroup_Offer(struct CtrGroupRow *row, const struct RfuGameData *data)
{
    row->type = data->tradeType;
    row->species = data->tradeSpecies;
    row->level = data->tradeLevel;
}

// The rows from `scroll` on, as many as fit.
static void CtrGroup_Page(struct CtrGroupView *view, u16 scroll, u16 total)
{
    view->total = total;
    view->numRows = min(total, CTR_GROUP_ROWS);
    view->scroll = min(scroll, total - view->numRows);
}

static void CtrGroup_BoardView(struct CtrGroupView *view)
{
    struct RfuPlayer *players = sWirelessLinkMain.uRoom->playerList->players;
    struct RfuGameData *own = GetHostRfuGameData();
    u16 scroll, row;
    u8 i;

    if (own->tradeSpecies != SPECIES_NONE)
        CtrGroup_Offer(&view->own, own);
    else
        view->own.name[0] = EOS;
    // The game's list has the player's own offer over the others', and EXIT under them.
    ListMenuGetScrollAndRow(sCtrBoardList, &scroll, &row);
    CtrGroup_Page(view, scroll != 0 ? scroll - 1 : 0, MAX_UNION_ROOM_LEADERS + 1);
    view->cursor = scroll + row != 0 ? scroll + row - 1 - view->scroll : 0;
    for (i = 0; i < view->numRows; i++)
    {
        s32 at = view->scroll + i < MAX_UNION_ROOM_LEADERS ? GetIndexOfNthTradeBoardOffer(players, view->scroll + i) : -1;

        if (at < 0)
            continue;
        CtrGroup_Row(&view->rows[i], &players[at]);
        CtrGroup_Offer(&view->rows[i], &players[at].rfu.data);
    }
    view->state = CTR_GROUP_VIEW_LIST;
}

bool8 CtrGroup_GetView(struct CtrGroupView *view)
{
    u8 i, state, *textState;
    bool8 choosing, waits;

    memset(view, 0, sizeof(*view));
    if (!CtrGroup_IsOpen())
        return FALSE;
    view->kind = sCtrGroupKind;
    view->cursor = 0xFF;
    view->title[0] = view->text[0] = EOS;
    for (i = 0; i < CTR_GROUP_ROWS; i++)
        view->rows[i].name[0] = EOS;
    CtrView_CopyText(view->own.name, gSaveBlock2Ptr->playerName, sizeof(view->own.name));
    view->own.id = ReadAsU16(gSaveBlock2Ptr->playerTrainerId);
    if (view->kind == CTR_GROUP_BOARD)
    {
        CtrGroup_BoardView(view);
        return TRUE;
    }
    if (gPlayerCurrActivity < ARRAY_COUNT(sLinkGroupActivityNameTexts) && sLinkGroupActivityNameTexts[gPlayerCurrActivity] != NULL)
        CtrView_CopyText(view->title, sLinkGroupActivityNameTexts[gPlayerCurrActivity], sizeof(view->title));
    if (view->kind == CTR_GROUP_JOIN)
    {
        struct WirelessLink_Group *data = sWirelessLinkMain.group;
        u16 scroll, row;

        ListMenuGetScrollAndRow(data->listTaskId, &scroll, &row);
        CtrGroup_Page(view, scroll, MAX_RFU_PLAYER_LIST_SIZE);
        view->cursor = scroll + row - view->scroll;
        for (i = 0; i < view->numRows; i++)
        {
            struct RfuPlayer *player = &data->playerList->players[view->scroll + i];

            if (player->groupScheduledAnim == UNION_ROOM_SPAWN_IN && !(player->rfu.data.activity & IN_UNION_ROOM))
                CtrGroup_Row(&view->rows[i], player);
        }
        state = data->state;
        textState = &data->textState;
        choosing = state == LG_STATE_CHOOSE_LEADER_HANDLE_INPUT;
        waits = state == LG_STATE_ASK_LEAVE_GROUP_HANDLE_INPUT;
    }
    else
    {
        struct WirelessLink_Leader *data = sWirelessLinkMain.leader;
        u8 most = GROUP_MAX(sPlayerActivityGroupSize), least = GROUP_MIN(sPlayerActivityGroupSize);

        // The player is the first of the game's list; here, over it.
        CtrGroup_Page(view, 0, most > 1 ? min(most, MAX_RFU_PLAYERS) - 1 : 1);
        for (i = 0; i < view->numRows; i++)
            if (data->playerList->players[i + 1].groupScheduledAnim == UNION_ROOM_SPAWN_IN)
                CtrGroup_Row(&view->rows[i], &data->playerList->players[i + 1]);
        state = data->state;
        textState = &data->textState;
        choosing = state == LL_STATE_AWAIT_PLAYERS;
        waits = state == LL_STATE_ACCEPT_NEW_MEMBER_PROMPT_HANDLE_INPUT || state == LL_STATE_MEMBERS_OK_PROMPT_HANDLE_INPUT
             || state == LL_STATE_CANCEL_PROMPT_HANDLE_INPUT;
        view->canStart = choosing && least != 0 && data->playerCount > least - 1;
    }
    CtrView_CopyText(view->text, sCtrGroupText, sizeof(view->text));
    if (CtrMenu_YesNoOpen())
        view->state = CTR_GROUP_VIEW_YESNO;
    else if (choosing)
        view->state = CTR_GROUP_VIEW_LIST;
    // One that waits to be read ends in the game's "go on" mark.
    else if (!waits && *textState != 0 && sCtrGroupAsks)
        view->state = CTR_GROUP_VIEW_MESSAGE;
    else
        view->state = CTR_GROUP_VIEW_WAIT;
    return TRUE;
}

// Development only (3ds_bottom_devmenu.inc): the TRADING BOARD as from its
// place on the wall, with offers of players who are not there. NO to their
// trade: there is nobody to answer a YES.
bool8 CtrUnionRoom_DevBoard(void)
{
    static const struct { u8 name[RFU_USER_NAME_LENGTH]; u16 species; u8 type, level; } offers[] =
    {
        {_("MAY"), SPECIES_TORCHIC, TYPE_WATER, 12},
        {_("WALLY"), SPECIES_RALTS, TYPE_NORMAL, 24},
        {_("STEVEN"), SPECIES_METAGROSS, TYPE_DRAGON, 78},
        {_("KAY"), SPECIES_EGG, TYPE_NORMAL, 5},
        {_("EDGAR"), SPECIES_FEEBAS, TYPE_FLYING, 100},
    };
    struct WirelessLink_URoom *uroom = sWirelessLinkMain.uRoom;
    u8 i;

    if (!FuncIsActiveTask(Task_RunUnionRoom) || uroom == NULL || uroom->state != UR_STATE_MAIN || uroom->playerList == NULL)
        return FALSE;
    for (i = 0; i < ARRAY_COUNT(offers); i++)
    {
        struct RfuPlayer *player = &uroom->playerList->players[i];

        memset(player, 0, sizeof(*player));
        memcpy(player->rfu.name, offers[i].name, sizeof(player->rfu.name));
        player->rfu.data.compatibility.language = GAME_LANGUAGE;
        player->rfu.data.compatibility.playerTrainerId[0] = 0x39 + i;
        player->rfu.data.compatibility.playerTrainerId[1] = 0x30;
        player->rfu.data.activity = IN_UNION_ROOM;
        player->rfu.data.tradeSpecies = offers[i].species;
        player->rfu.data.tradeType = offers[i].type;
        player->rfu.data.tradeLevel = offers[i].level;
        player->groupScheduledAnim = UNION_ROOM_SPAWN_IN;
    }
    StartScriptInteraction();
    StringCopy(gStringVar1, gSaveBlock2Ptr->playerName);
    uroom->state = UR_STATE_CHECK_TRADING_BOARD;
    return TRUE;
}
