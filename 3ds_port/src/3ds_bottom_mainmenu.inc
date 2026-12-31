/* Part of 3ds_bottom_ui.c: the main menu of a device with one screen (included after 3ds_bottom_startmenu.inc). */

/* ------------------------------------------------------------------------ */
/* The single screen's main menu                                            */
/* ------------------------------------------------------------------------ */

/*
 * With two screens the main menu is the bottom one's buttons under the saved
 * game's card (3ds_bottom_title_top.inc). With one, and NEW SINGLE-SCREEN
 * MENUS on, both are on it: the buttons down the right side, as the bottom
 * screen draws them (DrawFieldMenu: slate, the focus' ring, CANCEL grey under
 * them), and the card in the start menu's window at their left, over the
 * title screen's Rayquaza. OPTION opens its page in that window, its button
 * lit meanwhile. Before there is a game, the game's logo has the window's
 * place.
 *
 * What the entries are, the cursor and what each does stay main_menu.c's
 * (CtrMenu_Custom), and CANCEL is walked to and chosen as below
 * (FieldMenuCancelKeys). Up for as long as the card of two screens is
 * (CtrMainMenu_CardUp): a message window of the menu's own shows as it is.
 */
#define MM_TOP SM_MARGIN        /* the buttons' room: as high as the window */
#define MM_ROOM MW_H
#define MM_BUTTON_H 40
#define MM_CANCEL_H 26
#define MM_HOLD 4               /* frames kept between two of the menu's callbacks */
#define MM_BACK_W 240
#define MM_BACK_H 160

const u32 *CtrTitleScreen_RayquazaArt(const u32 **tilemap);

typedef struct
{
    u8 count, cursor, onCancel, keys;
    u8 text[CTR_FM_MAX][CTR_FM_TEXT];
} MainMenuPlates;

static MainMenuPlates sMainPlates;

/* The title's art, made once: Rayquaza as the title screen has it, and the
 * logo over the version's name. */
static u32 *sMainBack, *sMainLogo;
static int sMainLogoW, sMainLogoH;

/* The title's palettes, of assets (graphics.c's symbols are only stubs of
 * them): past their end, black. */
#define TITLE_COLOURS 256
static bool8 TitlePalette(const u16 *asset, u16 *out)
{
    memset(out, 0, TITLE_COLOURS * sizeof(u16));
    return Port_LoadAssetPointerToBuffer(asset, out, TITLE_COLOURS * sizeof(u16));
}

static u32 TitleColour(u16 c)
{
    return (u32)((c & 31) * 255 / 31) | (u32)(((c >> 5) & 31) * 255 / 31) << 8
         | (u32)(((c >> 10) & 31) * 255 / 31) << 16 | 0xFF000000u;
}

static void MakeMainBack(void)
{
    const u32 *mapLz, *gfxLz = CtrTitleScreen_RayquazaArt(&mapLz);
    u32 gfxSize = 0, mapSize = 0;
    u8 *gfx = Unlz(gfxLz, &gfxSize);
    u16 *map = Unlz(mapLz, &mapSize), pal[TITLE_COLOURS];

    sMainBack = malloc(MM_BACK_W * MM_BACK_H * sizeof(u32));
    if (gfx && map && sMainBack && TitlePalette(gTitleScreenBgPalettes, pal))
        for (int y = 0; y < MM_BACK_H; ++y)
            for (int x = 0; x < MM_BACK_W; ++x)
            {
                u32 at = (y / 8) * 32 + x / 8;
                u16 e = at * 2 + 1 < mapSize ? map[at] : 0;
                int px = (e & 0x400) ? 7 - x % 8 : x % 8, py = (e & 0x800) ? 7 - y % 8 : y % 8;
                u32 byte = (e & 0x3FF) * 32 + py * 4 + px / 2;
                u8 index = byte < gfxSize ? (gfx[byte] >> ((px & 1) * 4)) & 15 : 0;

                sMainBack[y * MM_BACK_W + x] = TitleColour(pal[index ? (e >> 12) * 16 + index : 0]);
            }
    else
    {
        free(sMainBack);
        sMainBack = NULL;
        CtrLog_Write(CTR_LOG_ERROR, "main menu: no backdrop");
    }
    free(gfx);
    free(map);
}

/* The logo's 256 x 256 map of 8bpp tiles and the version's two 64 x 32
 * sprites, into `whole` (256 wide); the rows and columns with ink. */
static void MakeMainLogo(void)
{
    enum { PW = 256, LOGO_ROWS = 64, VER_W = 128, VER_H = 32, GAP = 2 };
    u32 gfxSize = 0, mapSize = 0, verSize = 0, *whole = calloc(PW * (LOGO_ROWS + GAP + VER_H), sizeof(u32));
    u8 *gfx = Unlz(gTitleScreenPokemonLogoGfx, &gfxSize), *map = Unlz(gTitleScreenPokemonLogoTilemap, &mapSize);
    u8 *ver = Unlz(gTitleScreenEmeraldVersionGfx, &verSize);
    u16 pal[TITLE_COLOURS], verPal[TITLE_COLOURS];
    int x0 = PW, x1 = 0, y0 = LOGO_ROWS, y1 = 0, vx0 = VER_W, vx1 = 0, vy0 = VER_H, vy1 = 0;

    if (whole && gfx && map && ver && TitlePalette(gTitleScreenBgPalettes, pal)
     && TitlePalette(gTitleScreenEmeraldVersionPal, verPal))
    {
        for (int y = 0; y < LOGO_ROWS; ++y)
            for (int x = 0; x < PW; ++x)
            {
                u32 at = (y / 8) * 32 + x / 8, byte = (at < mapSize ? map[at] : 0) * 64 + (y % 8) * 8 + x % 8;

                if (byte >= gfxSize || !gfx[byte])
                    continue;
                whole[y * PW + x] = TitleColour(pal[gfx[byte]]);
                x0 = x < x0 ? x : x0;
                x1 = x >= x1 ? x + 1 : x1;
                y0 = y < y0 ? y : y0;
                y1 = y >= y1 ? y + 1 : y1;
            }
        #define VERSION_AT(x, y) ((((x) / 64) * 32 + ((y) / 8) * 8 + ((x) % 64) / 8) * 64 + ((y) % 8) * 8 + (x) % 8)
        for (int y = 0; y < VER_H; ++y)
            for (int x = 0; x < VER_W; ++x)
                if ((u32)VERSION_AT(x, y) < verSize && ver[VERSION_AT(x, y)])
                {
                    vx0 = x < vx0 ? x : vx0;
                    vx1 = x >= vx1 ? x + 1 : vx1;
                    vy0 = y < vy0 ? y : vy0;
                    vy1 = y >= vy1 ? y + 1 : vy1;
                }
        if (x1 > x0 && vx1 > vx0)
        {
            int w = x1 - x0 > vx1 - vx0 ? x1 - x0 : vx1 - vx0, h = y1 - y0 + GAP + vy1 - vy0;

            sMainLogo = calloc(w * h, sizeof(u32));
            for (int y = y0; sMainLogo && y < y1; ++y)
                memcpy(&sMainLogo[(y - y0) * w + (w - (x1 - x0)) / 2], &whole[y * PW + x0], (x1 - x0) * sizeof(u32));
            for (int y = vy0; sMainLogo && y < vy1; ++y)
                for (int x = vx0; x < vx1; ++x)
                {
                    u8 index = ver[VERSION_AT(x, y)];

                    if (index)
                        sMainLogo[(y1 - y0 + GAP + y - vy0) * w + (w - (vx1 - vx0)) / 2 + x - vx0]
                            = TitleColour(verPal[index & 15]);
                }
            sMainLogoW = w;
            sMainLogoH = h;
        }
        #undef VERSION_AT
    }
    free(whole);
    free(gfx);
    free(map);
    free(ver);
}

/* DrawFieldMenu's buttons and measures, in the column beside the window: the
 * picture is the block of them, CANCEL under the entries. */
static int MainMenuButtonH(int count)
{
    int h = (MM_ROOM - MM_CANCEL_H - count * FM_GAP) / count;

    return h > MM_BUTTON_H ? MM_BUTTON_H : h;
}

static int MainMenuBlockH(int count)
{
    return count * (MainMenuButtonH(count) + FM_GAP) + MM_CANCEL_H;
}

static bool8 DrawMainMenuPlates(const void *view)
{
    const MainMenuPlates *v = view;
    int bh = MainMenuButtonH(v->count);

    for (int i = 0; i <= v->count; ++i)
    {
        bool8 cancel = i == v->count, here = cancel ? v->onCancel : i == v->cursor && !v->onCancel;
        const u8 *text = cancel ? Ascii(FM_CANCEL_TEXT) : v->text[i];
        int h = cancel ? MM_CANCEL_H : bh;
        int oy = Plate(SM_MARGIN, SM_MARGIN + i * (bh + FM_GAP), SM_W, h,
                       here && !v->keys ? sEmerald : cancel ? sCancelGrey : sSlate,
                       here && v->keys ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);

        TextIn(text, SM_MARGIN, oy, SM_W, h, FitFont(&sNormal, text, SM_W - 8), 'c', STYLE_WHITE, 4);
    }
    return TRUE;
}

/* The menu has not asked for its buttons yet (it fades in first): the ones it
 * will ask for. */
static void FirstMainPlates(MainMenuPlates *p)
{
    memset(p, 0, sizeof(*p));
    if (sMainMenu.saved)
        StringCopy(p->text[p->count++], gText_MainMenuContinue);
    StringCopy(p->text[p->count++], gText_MainMenuNewGame);
    if (sMainMenu.saved && IsMysteryGiftEnabled())
        StringCopy(p->text[p->count++], gText_MainMenuMysteryGift);
    StringCopy(p->text[p->count++], gText_MainMenuOption);
    p->keys = TRUE;
}

static void MainMenuCard(void)
{
    static ViewState card;

    /* As TitleTopFrame: counted afresh, not the field card's cache. */
    memset(&card, 0, sizeof(card));
    SnapshotCard(&card);
    sMainMenu.place = Overworld_GetMapHeaderByGroupAndId(gSaveBlock1Ptr->location.mapGroup,
                                                         gSaveBlock1Ptr->location.mapNum)->regionMapSectionId;
    StringCopy(sMainMenu.name, card.name);
    sMainMenu.id = card.id;
    sMainMenu.money = card.money;
    sMainMenu.hours = card.hours;
    sMainMenu.minutes = card.minutes;
    sMainMenu.hasDex = card.hasDex;
    sMainMenu.badges = card.badges;
    sMainMenu.dex = CardDexCount(card.hasDex);
    sMainMenu.stars = CardStars();
    sMainMenu.gender = gSaveBlock2Ptr->playerGender ? FEMALE : MALE;
}

/* Every frame, before WindowFrame. */
static void MainMenuFrame(u8 mode)
{
    static MainMenuPlates drawn;
    static bool8 cardKept;
    static struct CtrFieldMenuView fm;
    CtrMainMenuPicture back;
    CtrStartMenuPicture pic;
    bool8 up = mode == MODE_OFF && CtrBottom_NewMenus() && CtrMainMenu_CardUp(), fresh = !sMainMenu.up;
    bool8 asks, towards;

    if (up)
        sMainMenu.hold = MM_HOLD;
    else if (sMainMenu.hold && (mode != MODE_OFF || !CtrBottom_NewMenus()))
        sMainMenu.hold = 0;
    else if (sMainMenu.hold)
        --sMainMenu.hold;
    if (!sMainMenu.hold)
    {
        if (sMainMenu.up)
        {
            CtrVideo_MainMenu(NULL);
            CtrVideo_StartMenu(NULL, FALSE);
            sPlatesShown = FALSE;
        }
        memset(&sMainMenu, 0, sizeof(sMainMenu));
        cardKept = FALSE;
        return;
    }
    if (fresh)
    {
        sMainMenu.up = TRUE;
        sMainMenu.saved = CtrMainMenu_SavedGame();
        if (!sMainBack)
            MakeMainBack();
        if (!sMainLogo)
            MakeMainLogo();
        FirstMainPlates(&sMainPlates);
        CtrLog_Write(CTR_LOG_VIDEO, "main menu: single screen's, %s", sMainMenu.saved ? "saved game" : "no game");
    }
    if (!cardKept && sMainMenu.saved)
        MainMenuCard();
    cardKept = TRUE;

    asks = CtrFieldMenu_GetView(&fm) && fm.count > 1;
    /* The game's fade: black on the way in and into what is chosen, white
     * back to the title. */
    towards = gPaletteFade.mode == 0 && gPaletteFade.blendColor == (RGB_WHITE & 0x7FFF);
    if (up && gPaletteFade.mode == 0)
    {
        sMainMenu.fade = gPaletteFade.y > 16 ? 16 : gPaletteFade.y;
        sMainMenu.white = towards;
    }
    /* OPTION opens beside its button and closes again: the menu does not
     * really leave, so the fades either way are not shown. */
    if (sMenuOptions || (asks && fm.locked && fm.cursor + 1 == fm.count && !towards))
        sMainMenu.still = TRUE;
    else if (asks && !fm.locked && !gPaletteFade.active)
        sMainMenu.still = FALSE;
    if (sMainMenu.still)
        sMainMenu.fade = 0;

    if (asks)
    {
        memset(&sMainPlates, 0, sizeof(sMainPlates));
        sMainPlates.count = fm.count;
        sMainPlates.cursor = fm.cursor;
        for (int i = 0; i < fm.count; ++i)
            StringCopy(sMainPlates.text[i], fm.text[i]);
    }
    sMainPlates.onCancel = sFmCancel;
    sMainPlates.keys = !sMainMenu.still;

    memset(&back, 0, sizeof(back));
    back.back = sMainBack;
    back.backW = MM_BACK_W;
    back.backH = MM_BACK_H;
    back.logo = sMainLogo;
    back.logoW = sMainLogoW;
    back.logoH = sMainLogoH;
    back.dark = sMainMenu.saved ? 97 : 51;
    back.fade = sMainMenu.fade;
    back.white = sMainMenu.white;
    back.card = !sMenuOptions;
    CtrVideo_MainMenu(&back);

    memset(&pic, 0, sizeof(pic));
    pic.menu = sStartMenuPic;
    pic.menuW = SM_PIC_W;
    pic.menuH = MainMenuBlockH(sMainPlates.count) + 2 * SM_MARGIN;
    pic.menuY = MM_TOP + (MM_ROOM - MainMenuBlockH(sMainPlates.count)) / 2 - SM_MARGIN;
    pic.margin = SM_MARGIN;
    fresh = fresh || memcmp(&drawn, &sMainPlates, sizeof(drawn)) != 0;
    if (fresh)
    {
        drawn = sMainPlates;
        OverlayPicture(DrawMainMenuPlates, &drawn, sStartMenuPic, pic.menuW, pic.menuH);
    }
    CtrVideo_StartMenu(&pic, fresh);
    sPlatesShown = TRUE;
}
