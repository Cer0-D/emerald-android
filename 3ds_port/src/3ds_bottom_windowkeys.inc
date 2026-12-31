/* Part of 3ds_bottom_ui.c: the buttons in the single screen's menu window. */

/* ------------------------------------------------------------------------ */
/* The menu window by the buttons                                           */
/* ------------------------------------------------------------------------ */

/*
 * What is tapped on the bottom screen has a cursor or a button in the menu
 * window (3ds_bottom_window.inc), and does it by the same tap: the map, the
 * trainer card and the Frontier Pass, the Nuzlocke tracker. OPTION and SAVE
 * have had the buttons all along (OptionKeys, SaveKeys), and the game's own
 * screens take them themselves. B goes back to the start menu.
 */

static void MoveFocus(u8 *focus, u8 to);
static void LeaveFocus(void);
static void MenuWindowBack(bool8 menu);
static bool8 MenuWindowBackTo(bool8 menu);

static void WindowBack(void)
{
    PlaySE(SE_SELECT);
    MenuWindowBack(TRUE);
    sPanelLatch = FALSE;
    LeaveFocus();
}

/* The map opens with its cursor where the player is, if the place there is
 * the one the player is in: a cave's cell is another place's. */
static void StartMapCursor(void)
{
    u8 x, y, mapsec = PlayerRegionPosition(&x, &y);

    sMapZoom = FALSE;
    sEncView = FALSE;
    sPickMapsec = MAPSEC_NONE;
    sPickX = x;
    sPickY = y;
    if (mapsec != MAPSEC_NONE && GetRegionMapSecIdAt(x, y) == mapsec)
    {
        sPickMapsec = mapsec;
        sPickPos = CtrRegionMap_PosWithinMapSec(x, y, mapsec);
    }
}

/* The Safari Zone's panel: its areas three by two, RETIRE under them. */
static void SafariKeys(u16 down)
{
    u8 to = sWinFocus <= SAFARI_AREAS ? sWinFocus : 0, from = to;

    if (down & A_BUTTON)
    {
        MapExtrasTap(to == SAFARI_AREAS ? HIT_SAFARI_RETIRE : HIT_SAFARI_AREA + to);
        return;
    }
    if (to == SAFARI_AREAS)
    {
        if (down & (DPAD_UP | DPAD_LEFT))
            to = SAFARI_AREAS - 1;
    }
    else if ((down & DPAD_LEFT) && to % 3)
        --to;
    else if (down & DPAD_RIGHT)
        to = to % 3 < 2 ? to + 1 : SAFARI_AREAS;
    else if ((down & DPAD_UP) && to >= 3)
        to -= 3;
    else if (down & DPAD_DOWN)
        to = to < 3 ? to + 3 : SAFARI_AREAS;
    /* The expansion's areas until it opens: stepped over. */
    while (to < SAFARI_AREAS && SafariAreaExpansion(to) && !sShown.sz.open)
        to = to > from ? to + 1 : to - 1;
    MoveFocus(&sWinFocus, to);
}

/* SELECT: the map and its wild page, the cursor's place and the method kept. */
static void MapPageTurn(void)
{
    u8 pick = sPickMapsec, page = sEncPage;

    MapExtrasTap(HIT_MAP_INFO);
    sPickMapsec = pick;
    sEncPage = page;
}

static void WindowMapKeys(u16 held, u16 down)
{
    if ((down & A_BUTTON) && sShown.clockNotice)
    {
        MapExtrasTap(HIT_CLOCK_NOTICE);
        return;
    }
    if (sShown.encView)
    {
        if (down & B_BUTTON)
        {
            if (sShown.sz.on)
                MapExtrasTap(HIT_MAP_INFO);
            else
                WindowBack();
        }
        else if ((down & SELECT_BUTTON) && !sShown.sz.on)
            MapPageTurn();
        else if (down & A_BUTTON)
            MapExtrasTap(HIT_MAP_FILTER);
        else if ((down & (L_BUTTON | R_BUTTON | DPAD_LEFT | DPAD_RIGHT)) && sShown.encPages > 1)
        {
            sEncPage = (sShown.encPage + ((down & (R_BUTTON | DPAD_RIGHT)) ? 1 : sShown.encPages - 1)) % sShown.encPages;
            PlaySE(SE_SELECT);
        }
        return;
    }
    if (down & B_BUTTON)
    {
        WindowBack();
        return;
    }
    if (sShown.sz.on)
    {
        SafariKeys(down);
        return;
    }
    if ((down & SELECT_BUTTON) && sShown.encOn)
        MapPageTurn();
    else if ((down & (L_BUTTON | R_BUTTON)) && !(sMapZoom && (down & R_BUTTON)) && (sMapZoom || (down & R_BUTTON)))
        MapTap(HIT_MAP_ZOOM);
    else if ((down & A_BUTTON) && sShown.flyNow)
    {
        MapTap(HIT_MAP_FLY_NOW);
        /* Off it goes: the window with it. */
        if (sPickMapsec == MAPSEC_NONE)
        {
            MenuWindowBackTo(FALSE);
            LeaveFocus();
        }
    }
    else
    {
        u8 was = sPickMapsec;

        FlyMapDpad(held & DPAD_ANY, down & DPAD_ANY);
        if (sPickMapsec != was)
            sEncPage = 0;       /* another place's, from its first method */
    }
}

/* The Frontier Pass' cursor: the symbols won over the Battle Points, MAP over
 * RECORD at their right. */
static u8 WonSymbol(int from, int dir)
{
    for (int i = from; i >= 0 && i < NUM_FRONTIER_FACILITIES; i += dir)
        if ((sShown.symbols >> (2 * i)) & 3)
            return WIN_PASS_SYMBOL + i;
    return WIN_NONE;
}

static void PassKeys(u16 down)
{
    u8 to = sWinFocus;

    if (down & A_BUTTON)
    {
        if (to == WIN_PASS_MAP || to == WIN_PASS_RECORD)
            PassTap(to == WIN_PASS_MAP ? HIT_PASS_MAP : HIT_PASS_RECORD);
        return;
    }
    switch (to)
    {
    case WIN_PASS_MAP:
        if (down & DPAD_DOWN)
            to = WIN_PASS_RECORD;
        else if (down & DPAD_LEFT)
            to = WonSymbol(NUM_FRONTIER_FACILITIES - 1, -1) != WIN_NONE ? WonSymbol(NUM_FRONTIER_FACILITIES - 1, -1)
                                                                        : WIN_PASS_POINTS;
        break;
    case WIN_PASS_RECORD:
        if (down & DPAD_UP)
            to = WIN_PASS_MAP;
        else if (down & DPAD_LEFT)
            to = WIN_PASS_POINTS;
        break;
    case WIN_PASS_POINTS:
        if ((down & DPAD_UP) && WonSymbol(0, 1) != WIN_NONE)
            to = WonSymbol(0, 1);
        else if (down & DPAD_RIGHT)
            to = WIN_PASS_RECORD;
        break;
    default:
        if (down & DPAD_DOWN)
            to = WIN_PASS_POINTS;
        else if (down & (DPAD_LEFT | DPAD_RIGHT))
        {
            to = WonSymbol(to - WIN_PASS_SYMBOL + ((down & DPAD_RIGHT) ? 1 : -1), (down & DPAD_RIGHT) ? 1 : -1);
            if (to == WIN_NONE)
                to = (down & DPAD_RIGHT) ? WIN_PASS_MAP : sWinFocus;
        }
        break;
    }
    MoveFocus(&sWinFocus, to);
}

static void WindowCardKeys(u16 down)
{
    if (sShown.cardView == CARD_VIEW_CARD)
    {
        if (down & B_BUTTON)
            WindowBack();
        else if (down & A_BUTTON)
            ActivateScreen(HIT_OK);
        else if ((down & SELECT_BUTTON) && sShown.hasPass)
        {
            ActivateScreen(HIT_YES);
            sWinFocus = WIN_PASS_MAP;
        }
        return;
    }
    if (down & B_BUTTON)
        PassBack();
    else if (sShown.cardView == CARD_VIEW_PASS)
        PassKeys(down);
    else if ((down & (DPAD_UP | DPAD_LEFT)) && sPassMapPos > 0)
        PassTap(HIT_PASS_FACILITY + sPassMapPos - 1);
    else if ((down & (DPAD_DOWN | DPAD_RIGHT)) && sPassMapPos + 1 < NUM_FRONTIER_FACILITIES)
        PassTap(HIT_PASS_FACILITY + sPassMapPos + 1);
}

/* The tracker's three rows: the area's three, the party, the two marks. */
static void WindowNuzlockeKeys(u16 down)
{
    u8 to = sWinFocus < WIN_NUZ_COUNT ? sWinFocus : 0;
    int row = to >= WIN_NUZ_FALLEN ? 2 : to >= WIN_NUZ_SLOT ? 1 : 0;
    static const u8 first[3] = {WIN_NUZ_STATUS, WIN_NUZ_SLOT, WIN_NUZ_FALLEN};
    int count[3] = {3, gPlayerPartyCount ? gPlayerPartyCount : 1, 2}, at = to - first[row], next = row;

    if (down & B_BUTTON)
    {
        WindowBack();
        return;
    }
    if (down & A_BUTTON)
    {
        ActivateScreen(row == 0 ? HIT_NUZ_STATUS + at : row == 1 ? HIT_NUZ_SLOT + at : HIT_NUZ_FALLEN + at);
        return;
    }
    if (down & DPAD_LEFT)
        at = at ? at - 1 : 0;
    else if (down & DPAD_RIGHT)
        at = at + 1 < count[row] ? at + 1 : at;
    else if ((down & DPAD_UP) && row > 0)
        next = row - 1;
    else if ((down & DPAD_DOWN) && row < 2)
        next = row + 1;
    /* To the one above or below it. */
    if (next != row)
    {
        static const u8 across[3] = {3, PARTY_SIZE, 2};

        at = (2 * at + 1) * across[next] / (2 * across[row]);
        if (at >= count[next])
            at = count[next] - 1;
    }
    MoveFocus(&sWinFocus, first[next] + at);
}

static void WindowKeys(u8 mode, u16 held, u16 down)
{
    static u8 section = SCR_COUNT;
    static u32 seen;

    /* Opened now: its cursor from the start. */
    if (section != sScreen || sFrames - seen > 1)
    {
        section = sScreen;
        sWinFocus = 0;
        if (section == SCR_MAP)
            StartMapCursor();
        if (section == SCR_MAP && sShown.sz.on && sShown.sz.area < SAFARI_AREAS)
            sWinFocus = sShown.sz.area;
        if (section == SCR_NUZLOCKE)
            sWinFocus = WIN_NUZ_STATUS;
    }
    seen = sFrames;
    if (sSwallow)
        return;     /* the A that opened it */
    switch (sScreen)
    {
    case SCR_MAP:
        WindowMapKeys(held, down);
        break;
    case SCR_CARD:
        WindowCardKeys(down);
        break;
    case SCR_NUZLOCKE:
        WindowNuzlockeKeys(down);
        break;
    default:
        if (down & B_BUTTON)
            WindowBack();
        break;
    }
}

/* ------------------------------------------------------------------------ */
/* The game's own screens in the menu window                                */
/* ------------------------------------------------------------------------ */

bool8 CtrBottom_MenuWindow(void)
{
    return sMw;
}

u8 CtrBottom_BagRows(void)
{
    return sMw ? 8 : LIVE_BAG_ROWS;
}

/* A menu or a question the window draws side by side, which the game goes
 * through with UP and DOWN (Menu_ProcessInputNoWrap). */
static bool8 RowOfButtons(void)
{
    switch (sShown.native)
    {
    case NATIVE_PARTY:
        return sShown.pv.yesNo;
    case NATIVE_BAG:
        return sShown.bv.state == CTR_BAG_VIEW_YESNO
            || (sShown.bv.state == CTR_BAG_VIEW_ACTIONS && sShown.bv.numEntries <= 2);  /* more: CtrBag_ContextStep */
    case NATIVE_SHOP:
        return sShown.sh.state == CTR_SHOP_VIEW_YESNO;
    case NATIVE_TRADE:
        return sShown.tr.state == CTR_TRADE_VIEW_YESNO;
    case NATIVE_PC_ITEMS:
    case NATIVE_RELEARNER:
    case NATIVE_POKEBLOCKS:
    case NATIVE_MAILBOX:
    case NATIVE_DECOR:
        return sShown.wl.state == CTR_WL_YESNO || sShown.wl.state == CTR_WL_MENU;
    case NATIVE_GROUP:
        return sShown.gr.state == CTR_GROUP_VIEW_YESNO;
    case NATIVE_EASY_CHAT:
        return sShown.ec.asks;
    case NATIVE_FACTORY:
        return sShown.fac.phase == CTR_FAC_MENU || sShown.fac.phase == CTR_FAC_YESNO;
    }
    return FALSE;
}

/* What the game sees of the buttons held: L and R, on the ends of the
 * window's tabs, are LEFT and RIGHT whatever the button mode; and on the
 * Pokédex's entry and its search only what the window does not do itself
 * (WindowGameKeys), in place of the cursor on the game's tabs. */
static u16 WindowGameHeld(u16 held)
{
    u16 lr = held & (L_BUTTON | R_BUTTON);

    if (!sMw || !sShown.win)
        return held;
    if (sShown.mode == MODE_NAMING && sShown.chat)
        return ChatAsks(&sShown.ch) ? held : held & ~(DPAD_ANY | L_BUTTON | R_BUTTON | SELECT_BUTTON);  /* ChatWindowKeys */
    if (sShown.mode == MODE_NAMING)
        return held & ~(L_BUTTON | R_BUTTON);   /* NamingWindowKeys */
    if (RowOfButtons())
    {
        u16 across = held & (DPAD_LEFT | DPAD_RIGHT);

        held &= ~(DPAD_LEFT | DPAD_RIGHT | L_BUTTON | R_BUTTON);
        return held | ((across & DPAD_LEFT) ? DPAD_UP : 0) | ((across & DPAD_RIGHT) ? DPAD_DOWN : 0);
    }
    switch (sShown.native)
    {
    case NATIVE_DEX:
        if (sShown.dx.state == CTR_DEX_VIEW_SEARCH)
            return 0;
        if (sShown.dx.state == CTR_DEX_VIEW_INFO)
            return held & (DPAD_UP | DPAD_DOWN | B_BUTTON);
        break;
    case NATIVE_SUMMARY:
        break;
    case NATIVE_BAG:
        if (!BagListShown(&sShown.bv))
            lr = 0;
        break;
    default:
        return held;
    }
    held &= ~(L_BUTTON | R_BUTTON);
    if (lr & L_BUTTON)
        held |= DPAD_LEFT;
    if (lr & R_BUTTON)
        held |= DPAD_RIGHT;
    return held;
}

/* The search's cursor: its parameters down, SEARCH and SHIFT under them. */
static void DexSearchKeys(u16 down, u16 held)
{
    static u8 frames;
    const struct CtrDexView *v = &sShown.dx;
    u8 to = sWinFocus;
    u16 across;

    if (v->searchState != CTR_DEX_SEARCH_CHOOSE)
    {
        if (down & (A_BUTTON | B_BUTTON))
            DexTap(&sShown, HIT_DEX_ANY);
        return;
    }
    if (down & B_BUTTON)
    {
        DexTap(&sShown, HIT_CANCEL);
        return;
    }
    if (to > CTR_DEX_PARAMS + 1)
        to = 0;
    while (to < CTR_DEX_PARAMS && !v->paramCount[to])
        ++to;
    sWinFocus = to;
    if (to >= CTR_DEX_PARAMS)
    {
        if (down & A_BUTTON)
            DexTap(&sShown, HIT_DEX_GO + to - CTR_DEX_PARAMS);
        else if (down & (DPAD_LEFT | DPAD_RIGHT))
            MoveFocus(&sWinFocus, CTR_DEX_PARAMS + ((down & DPAD_RIGHT) != 0));
        else if (down & DPAD_UP)
        {
            for (to = CTR_DEX_PARAMS - 1; to > 0 && !v->paramCount[to]; --to)
                ;
            MoveFocus(&sWinFocus, to);
        }
        return;
    }
    /* LEFT and RIGHT change it, held on after a moment. */
    across = down & (DPAD_LEFT | DPAD_RIGHT | A_BUTTON);
    if (across)
        frames = 0;
    else if (!(held & (DPAD_LEFT | DPAD_RIGHT)))
        frames = 0;
    else if (++frames >= 20)
    {
        frames = 14;
        across = held & (DPAD_LEFT | DPAD_RIGHT);
    }
    if (across)
        DexTap(&sShown, HIT_DEX_PARAM + to * 2 + !(across & DPAD_LEFT));
    else if (down & DPAD_UP)
    {
        for (int i = to - 1; i >= 0; --i)
            if (v->paramCount[i])
            {
                MoveFocus(&sWinFocus, i);
                break;
            }
    }
    else if (down & DPAD_DOWN)
    {
        for (++to; to < CTR_DEX_PARAMS && !v->paramCount[to]; ++to)
            ;
        MoveFocus(&sWinFocus, to);
    }
}

/* The naming screen's L and R: the tab before and after, as a tap on it. The
 * game turns its pages one way, with SELECT, and takes nothing meanwhile: a
 * press then waits for it. The other buttons are the game's own. */
static void NamingWindowKeys(u16 down)
{
    static u8 want = NAME_TABS;
    u8 tab = NameTabOfPage(sShown.nm.page);

    /* The game prints where the Pokémon went in two pages, unseen, and would
     * take a first A for the second: the window has them both already. */
    if (sShown.mode == MODE_NAMING && sShown.nm.state == CTR_NAMING_VIEW_MESSAGE && (down & A_BUTTON))
        DeactivateAllTextPrinters();
    if (sShown.mode != MODE_NAMING || !sShown.win || !NamingKeysShown(&sShown.nm))
    {
        want = NAME_TABS;
        return;
    }
    if (down & (L_BUTTON | R_BUTTON))
        want = ((want < NAME_TABS ? want : tab) + ((down & R_BUTTON) ? 1 : NAME_TABS - 1)) % NAME_TABS;
    if (want == NAME_TABS || sShown.nm.state != CTR_NAMING_VIEW_KEYS)
        return;
    if (want != tab)
        NamingTap(HIT_NAME_TAB + want);
    want = NAME_TABS;
}

/*
 * The chat's: its keys lie ten across, two of the game's rows side by side
 * (the registered texts two by five), so the D-pad moves the game's cursor
 * from here. L and R go through the tabs without the game's page menu, and
 * SELECT is its R: the last letter's case, or the text to register.
 */
static void ChatWindowKeys(u16 down, u16 held)
{
    static u8 want = 4, frames;
    const struct CtrChatView *v = &sShown.ch;
    bool8 keys = v->state == CTR_CHAT_VIEW_KEYS;
    int cols, x, y;
    u16 pad = down & DPAD_ANY;

    if (sShown.mode != MODE_NAMING || !sShown.chat || !sShown.win
     || !(keys || v->state == CTR_CHAT_VIEW_BUSY || v->state == CTR_CHAT_VIEW_PICK))
    {
        want = 4;
        frames = 0;
        return;
    }
    /* Held on after a moment, as the game's own. */
    if (pad || !(held & DPAD_ANY))
        frames = 0;
    else if (++frames >= 20)
    {
        frames = 15;
        pad = held & DPAD_ANY;
    }
    if ((down & (L_BUTTON | R_BUTTON)) && v->state != CTR_CHAT_VIEW_PICK)
        want = ((want < 4 ? want : v->page) + ((down & R_BUTTON) ? 1 : 3)) % 4;
    if (keys && want < 4)
    {
        if (want != v->page)
            CtrChat_NativeTap(CTR_CHAT_TAP_PAGE, want, 0);
        want = 4;
        return;
    }
    if (keys && (down & SELECT_BUTTON))
    {
        CtrChat_NativeTap(CTR_CHAT_TAP_CASE, 0, 0);
        return;
    }
    if (!pad || v->state == CTR_CHAT_VIEW_BUSY)
        return;
    cols = v->page == CTR_CHAT_PAGE_REGISTER ? 1 : CTR_CHAT_COLS;
    x = (v->row & 1) * cols + (cols > 1 ? v->col : 0);
    y = v->row / 2;
    if (pad & (DPAD_LEFT | DPAD_RIGHT))
        x = (x + ((pad & DPAD_RIGHT) ? 1 : 2 * cols - 1)) % (2 * cols);
    else
        y = (y + ((pad & DPAD_DOWN) ? 1 : CTR_CHAT_ROWS / 2 - 1)) % (CTR_CHAT_ROWS / 2);
    CtrChat_NativeTap(CTR_CHAT_TAP_CURSOR, cols > 1 ? x % cols : 0, 2 * y + x / cols);
}

static void WindowGameKeys(u16 down, u16 held)
{
    static u8 dexState;
    u8 state = sShown.native == NATIVE_DEX ? sShown.dx.state : CTR_DEX_VIEW_NONE;

    if (state != dexState)
    {
        dexState = state;
        sWinFocus = 0;
    }
    if (sSwallow || state == CTR_DEX_VIEW_NONE)
        return;
    if (state == CTR_DEX_VIEW_SEARCH)
        DexSearchKeys(down, held);
    else if (state == CTR_DEX_VIEW_INFO && (down & (R_BUTTON | DPAD_RIGHT)))
        DexTap(&sShown, HIT_DEX_TAB + 1);
    else if (state == CTR_DEX_VIEW_AREA && (down & (L_BUTTON | DPAD_LEFT)))
        DexTap(&sShown, HIT_DEX_TAB);
    else
        return;
    /* The page it goes to is not to see that button pressed as well. */
    if (state != CTR_DEX_VIEW_SEARCH || (down & (A_BUTTON | B_BUTTON)))
        sSwallow = TRUE;
}
