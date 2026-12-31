/* Part of 3ds_bottom_ui.c: the start menu of a device with one screen. */

/* ------------------------------------------------------------------------ */
/* The single screen's start menu                                           */
/* ------------------------------------------------------------------------ */

/*
 * With one screen, START used to open the window for the bottom screen. With
 * NEW SINGLE-SCREEN MENUS on (GENERAL > MENUS, the default) it opens a start
 * menu of its own: down the right side of the game's picture, a plate an
 * entry, each with its section's icon and name - the dock, stood on end. The
 * art is the dock's; nothing is drawn for it.
 *
 * start_menu.c runs it (CtrStartMenu_GetView): what is in it, the cursor, the
 * player and the people frozen meanwhile. It takes the buttons only, no
 * touches: it is on the top screen, which has none on a 3DS. Here it is drawn,
 * and an entry chosen in it opened, as if chosen from the dock: in a window
 * beside these plates (3ds_bottom_window.inc), which stay, the open one lit.
 * The window remembers where it came from (sPanelFromMenu): B out of a
 * section, or out of a screen of the game's own, closes it and gives the
 * buttons back to the menu, on the same entry. START closes both, and X is
 * START everywhere here (on the field, CtrBottom_FilterKeys).
 */

#define SM_MARGIN 8             /* room round the plates for their shadow and ring */
#define SM_W 112
#define SM_PIC_W (SM_W + 2 * SM_MARGIN)
#define SM_PIC_H 240
#define SM_ICON_W 30
#define SM_INFO_W 112
#define SM_INFO_H 38
#define SM_INFO_PIC_W (SM_INFO_W + 2 * SM_MARGIN)
#define SM_INFO_PIC_H (SM_INFO_H + 2 * SM_MARGIN)

/* start_menu.c's MENU_ACTION_* past the ones START_* names. */
enum { SMA_SAVE = 5, SMA_OPTION = 6, SMA_PLAYER_LINK = 9, SMA_REST = 10, SMA_RETIRE = 11, SMA_PYRAMID_BAG = 12,
       SMA_MAP = 13, SMA_NUZLOCKE = 14 };

static bool8 sStartMenuShown;
static u32 sStartMenuPic[SM_PIC_W * SM_PIC_H], sStartMenuInfoPic[SM_INFO_PIC_W * SM_INFO_PIC_H];

/* The section an entry is, or SCR_COUNT (RETIRE). */
static u8 StartMenuSection(u8 action)
{
    switch (action)
    {
    case START_POKEDEX: return SCR_POKEDEX;
    case START_POKEMON: return SCR_POKEMON;
    case START_BAG:
    case SMA_PYRAMID_BAG: return SCR_BAG;
    case START_POKENAV: return SCR_POKENAV;
    case START_PLAYER:
    case SMA_PLAYER_LINK: return SCR_CARD;
    case SMA_SAVE:
    case SMA_REST: return SCR_SAVE;
    case SMA_OPTION: return SCR_OPTION;
    case SMA_MAP: return SCR_MAP;
    case SMA_NUZLOCKE: return SCR_NUZLOCKE;
    }
    return SCR_COUNT;
}

/* The rows' height and step: nine only fit a little closer. */
static void StartMenuRows(int count, int *h, int *step)
{
    *h = count > 8 ? 23 : 25;
    *step = count > 8 ? 25 : 28;
}

static int StartMenuHeight(int count)
{
    int h, step;

    StartMenuRows(count, &h, &step);
    return 2 * SM_MARGIN + (count - 1) * step + h;
}

/* Whether the plates have the buttons: not while an entry's window is open. */
static bool8 sStartMenuKeys = TRUE;

/* FALSE: an icon is not in yet, to be drawn again. */
static bool8 DrawStartMenu(const void *view)
{
    const struct CtrStartMenuView *v = view;
    bool8 whole = TRUE;
    int h, step;

    StartMenuRows(v->count, &h, &step);
    for (int i = 0; i < v->count; ++i)
    {
        u8 screen = StartMenuSection(v->action[i]);
        bool8 here = i == v->cursor, grey = (v->grey >> i) & 1;
        int y = SM_MARGIN + i * step, icon2x = 2 * (SM_MARGIN + SM_ICON_W / 2 + 1), oy;
        const u8 *name;

        oy = Plate(SM_MARGIN, y, SM_W, h, grey ? sOffGrey : here ? sEmerald : sLight,
                   here && sStartMenuKeys ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
        if (screen < SCR_COUNT)
        {
            const Icon *icon = &sRes.column[screen];

            IconCentred(icon->tiles, icon->size, icon2x, 2 * oy + h - 1, icon->pal.c, grey);
            name = v->action[i] == SMA_REST ? gText_MenuRest : SectionName(screen);
        }
        else
        {
            /* RETIRE: the Escape Rope, as on the Safari Zone's panel. */
            int slot = ItemIcon(ITEM_ESCAPE_ROPE);

            if (slot >= 0)
                IconCentred(sItemIcons[slot].tiles, 3, icon2x, 2 * oy + h - 1, sItemIcons[slot].pal.c, FALSE);
            else
                whole = FALSE;
            name = gText_MenuRetire;
        }
        TextIn(name, SM_MARGIN + SM_ICON_W, oy, SM_W - SM_ICON_W, h, &sNormal, 'l',
               here && !grey ? STYLE_WHITE : STYLE_INK, 4);
    }
    return whole;
}

/* The Safari Balls left or the Pyramid's floor: the original's two lines. */
static bool8 DrawStartMenuInfo(const void *view)
{
    const struct CtrStartMenuView *v = view;
    u8 line[CTR_SM_INFO];
    int row = 0, n = 0, oy = Plate(SM_MARGIN, SM_MARGIN, SM_INFO_W, SM_INFO_H, sLight, PLATE_STATE_NORMAL);

    for (int i = 0; i < CTR_SM_INFO && row < 2; ++i)
    {
        if (v->info[i] != EOS && v->info[i] != CHAR_NEWLINE)
        {
            line[n++] = v->info[i];
            continue;
        }
        line[n] = EOS;
        TextIn(line, SM_MARGIN, oy + 2 + row * 16, SM_INFO_W, 18, &sNormal, 'l', STYLE_INK, 8);
        ++row;
        n = 0;
        if (v->info[i] == EOS)
            break;
    }
    return TRUE;
}

/* An entry chosen: the window opens on its section, as from the dock. */
static void OpenChosen(u8 mode)
{
    static u8 waited;
    u8 screen = sMenuChosen;

    if (screen >= SCR_COUNT)
    {
        waited = 0;
        return;
    }
    if (mode != MODE_FIELD || !FieldIdle())
    {
        /* The field did not come free (a script began): dropped. */
        if (++waited > 30)
            sMenuChosen = SCR_COUNT;
        return;
    }
    sMenuChosen = SCR_COUNT;
    if (!((EnabledScreens() >> screen) & 1))
        return;
    sScreen = SCR_MAP;
    sFocus = screen;
    sPanelLatch = sPanelFromMenu = TRUE;
    sPanelStay = TRUE;          /* unless a screen of the game's is asked for (StartPlan) */
    ChooseColumnItem(mode, screen);
    sSwallow = TRUE;            /* the A that chose it is not the section's */
    sPanelVeil = !sPanelStay;
    sWinSection = screen;
    sWinFocus = 0;
    CtrLog_Write(CTR_LOG_INPUT, "start menu: section %u%s", screen, sPanelStay ? "" : ", the game's screen");
}

/* start_menu.c: the menu has closed on this entry. */
void CtrBottom_MenuChosen(u8 action)
{
    sMenuChosen = StartMenuSection(action);
}

/* start_menu.c: R in the menu. TRUE: the menu closes for the Remote PC, as R
 * on the dock opens it. */
bool8 CtrBottom_MenuRemotePc(void)
{
    if ((CtrInput_Get()->held & CTR_SOFT_RESET_KEYS) == CTR_SOFT_RESET_KEYS || !RemotePcAllowed())
        return FALSE;
    sMenuRemotePc = TRUE;
    return TRUE;
}

static void OpenRemotePc(u8 mode)
{
    static u8 waited;

    if (!sMenuRemotePc)
    {
        waited = 0;
        return;
    }
    if (mode == MODE_FIELD && RemotePcAvailable())
        CtrStorage_OpenRemote();
    else if (++waited <= 30)
        return;
    sMenuRemotePc = FALSE;
}

/*
 * The window opened from the menu shows nothing while a screen of the game's
 * own is on its way to it, or once that has closed for the menu: it would be
 * the map and the dock for half a second each way.
 */
static void PanelVeil(u8 mode)
{
    static u8 last = MODE_OFF;

    if (!sPanelFromMenu || sPanelStay || sMapFly || sFocus != FOCUS_NONE || sInside != INSIDE_NONE)
        sPanelVeil = FALSE;
    else if (mode != MODE_FIELD)
        sPanelVeil = FALSE;
    else if (last != MODE_FIELD && !sLeaveWanted && sLeaveTo >= SCR_COUNT)
        sPanelVeil = TRUE;
    /* On its way out, until the field is there (between two of the game's
     * screens chosen from the dock the last one's picture stays). */
    if (mode != MODE_FIELD || gMain.callback2 == CB2_Overworld)
        last = mode;
    if (sMenuReopen || (sPanelQuit && mode == MODE_FIELD))
        sPanelVeil = TRUE;
}

/* The window opened from the menu closes: `menu`, for the menu to open again.
 * FALSE: it was not opened from there, or the menu has been turned off. */
static bool8 MenuWindowBackTo(bool8 menu)
{
    if (!sPanelFromMenu)
        return FALSE;
    sPanelFromMenu = sPanelQuit = FALSE;
    if (menu && !CtrBottom_NewMenus())
        return FALSE;           /* NEW SINGLE-SCREEN MENUS turned off in it: the dock */
    sPanelLatch = FALSE;
    LeaveFocus();
    sMenuReopen = menu;
    sMenuReopenWait = 0;
    return TRUE;
}

static void MenuWindowBack(bool8 menu)
{
    MenuWindowBackTo(menu);
}

/* START or X in that window: gone, back to the game. A screen of the game's
 * own is left first, as the dock's MAP leaves it. FALSE: the button is the dock's. */
static bool8 CloseMenuWindow(u8 mode)
{
    if (mode == MODE_FIELD)
    {
        /* On its way in or out, or the save being written: not now. */
        if (sPanelVeil || sSession.active || sPlan.kind != PLAN_NONE
         || (sScreen == SCR_SAVE && sSaveStep == SAVE_SAVING))
            return TRUE;
        PlaySE(SE_SELECT);
        if (!MenuWindowBackTo(FALSE))
            return FALSE;       /* the menu was turned off in it: the dock */
        return TRUE;
    }
    if (sFocus != FOCUS_NONE)
        LeaveFocus();
    Activate(HIT_COLUMN + SCR_MAP, mode);
    if (sLeaveTo == SCR_MAP)
    {
        sPanelQuit = PANEL_QUIT_GAME;
        sPanelStay = FALSE;
    }
    return TRUE;
}

/* The menu asked for again and not up yet: its task runs a frame later, and
 * the plates stay meanwhile, or they would blink. A few frames at most. */
#define MENU_OPENING_FRAMES 8
static u8 sMenuOpening;

/* The menu again, as soon as the field is free for it. */
static void ReopenStartMenu(void)
{
    if (FieldIdle() && CtrBottom_NewMenus())
    {
        sMenuReopen = sPanelVeil = FALSE;
        sMenuOpening = MENU_OPENING_FRAMES;
        CtrStartMenu_Open();
    }
    else if (++sMenuReopenWait > 60 || ScriptContext_IsEnabled())
        sMenuReopen = sPanelVeil = FALSE;
}

/* The menu as last shown, and whether its plates are on the screen. */
static struct CtrStartMenuView sMenuView;
static bool8 sPlatesShown;

/* The plates to the screen, drawn when they change; `keys`, the menu itself. */
static void ShowPlates(struct CtrStartMenuView v, bool8 keys)
{
    static bool8 whole;
    CtrStartMenuPicture pic;
    bool8 fresh;

    if (!keys)
        v.info[0] = EOS;        /* the window lies where it would be */
    fresh = !sPlatesShown || !whole || keys != sStartMenuKeys || memcmp(&v, &sMenuView, sizeof(v)) != 0;
    sStartMenuKeys = keys;
    memset(&pic, 0, sizeof(pic));
    pic.menu = sStartMenuPic;
    pic.menuW = SM_PIC_W;
    pic.margin = SM_MARGIN;
    pic.menuH = StartMenuHeight(v.count);
    if (v.info[0] != EOS)
    {
        pic.info = sStartMenuInfoPic;
        pic.infoW = SM_INFO_PIC_W;
        pic.infoH = SM_INFO_PIC_H;
    }
    if (fresh)
    {
        whole = OverlayPicture(DrawStartMenu, &v, sStartMenuPic, pic.menuW, pic.menuH);
        if (pic.info)
            OverlayPicture(DrawStartMenuInfo, &v, sStartMenuInfoPic, pic.infoW, pic.infoH);
        sMenuView = v;
    }
    sPlatesShown = TRUE;
    CtrVideo_StartMenu(&pic, fresh);
}

/* Every frame: the menu itself. */
static void StartMenuFrame(u8 mode)
{
    struct CtrStartMenuView v;

    OpenChosen(mode);
    OpenRemotePc(mode);
    sStartMenuShown = CtrBottom_NewMenus() && CtrStartMenu_GetView(&v);
    if (sStartMenuShown)
        ShowPlates(v, TRUE);
}

/* Into the menu window's layout or back to the bottom screen's: everything
 * kept from the other is drawn again. */
static void SetWindowLayout(bool8 in)
{
    if (in == sMw)
        return;
    sMw = in;
#ifdef PLATFORM_ANDROID
    gCtrBottomWinX = in ? MW_GAME_X : WIN_X_CENTRED;
    gCtrBottomWinScreenY = in ? MW_GAME_Y : CTR_BOTTOM_WIN_Y + CTR_BOTTOM_EXTRA / 2;
#endif
    sForceRedraw = TRUE;
    sMapCache.valid = sMapShotOk = FALSE;
    sHitCount = 0;
}

/*
 * Every frame, after the buttons and before the section's state is read: the
 * window beside the menu for what was opened from it, and the plates that
 * stay on show while it is up or on its way in or out. A screen of the
 * game's own that is not one of the
 * menu's has the window for the bottom screen instead, as without this menu.
 *
 * A battle's party menu, bag and summary have the window too, alone in the
 * middle: no plates, nothing to go back to but the battle. So have the page
 * of a mon just caught, once the game has it up, and the naming screen, from
 * wherever it is opened; it shows once its question is printed. And so has
 * what the game opens itself (WindowByGame): the bag to sell from, the party
 * to choose one of, the shop, a trade, a letter.
 */
static void WindowFrame(u8 mode)
{
    bool8 in = sMw, window, plates, covered = sUpdateShown && !CtrBottom_NewMenus();

    /* The main menu's: its card, or OPTION's page (MainMenuFrame has the buttons). */
    if (sMainMenu.up)
    {
        SetWindowLayout(TRUE);
        CtrVideo_MenuWindow(sMainMenu.saved || sMenuOptions ? WindowPicture() : NULL);
        return;
    }
    if (!sSession.active)
        sWindowAlone = FALSE;
    if (NamingWindow(mode))
        in = sWindowAlone = TRUE;
    else if (BattleWindows())
    {
        in = mode == MODE_PARTY_MENU || mode == MODE_BAG_MENU || mode == MODE_SUMMARY || mode == MODE_DEX_CAUGHT;
        if (in)
            sWindowAlone = TRUE;
    }
    else if (WindowByGame(mode))
        in = sWindowAlone = TRUE;
    else if (!sPanelFromMenu || !sInGame || !CtrBottom_NewMenus() || CtrVideo_BottomWhole())
        in = FALSE;
    else if (mode == MODE_PAD || mode == MODE_NAMING || mode == MODE_STORAGE || mode == MODE_DEX_CAUGHT
             || mode >= MODE_BATTLE_INFO)
        in = FALSE;
    else if (mode != MODE_OFF)
        in = TRUE;
    SetWindowLayout(in);
    if (mode != MODE_FIELD || !sPanelVeil)
        sWinSection = SCR_COUNT;        /* there */
    window = sMw && !covered && (!sPanelVeil || sWinSection < SCR_COUNT)
          && (mode != MODE_NAMING || (sState.mode == MODE_NAMING && sState.win
                                      && (sState.chat ? sState.ch.state != CTR_CHAT_VIEW_NONE
                                                      : sState.nm.state != CTR_NAMING_VIEW_NONE)))
          && (mode != MODE_WINDOW || (sState.mode == MODE_WINDOW && sState.win && sState.native != NATIVE_BLANK))
          && (mode != MODE_DEX_CAUGHT || (sState.mode == MODE_DEX_CAUGHT && sState.win && sState.native == NATIVE_DEX));
    CtrVideo_MenuWindow(window ? WindowPicture() : NULL);
    if (sStartMenuShown)
    {
        sMenuOpening = 0;
        return;
    }
    if (sMenuOpening)
        --sMenuOpening;
    plates = sMenuView.count && !covered && !sWindowAlone
          && (window || sMenuReopen || sMenuOpening || sMenuChosen < SCR_COUNT
              || (sPanelVeil && sPanelFromMenu && sPanelQuit != PANEL_QUIT_GAME));
    if (plates)
    {
        struct CtrStartMenuView v = sMenuView;
        /* On the field the section as it is now: sState is still the last
         * frame's, and the one before would light up as this one opens. */
        u8 screen = sWinSection < SCR_COUNT ? sWinSection : mode == MODE_FIELD ? sScreen : sState.screen;

        /* A section opened from another one (OPTION's Nuzlocke tracker). */
        for (int i = 0; window && i < v.count; ++i)
            if (StartMenuSection(v.action[i]) == screen)
                v.cursor = i;
        ShowPlates(v, FALSE);
    }
    else if (sPlatesShown)
    {
        CtrVideo_StartMenu(NULL, FALSE);
        sPlatesShown = FALSE;
    }
}
