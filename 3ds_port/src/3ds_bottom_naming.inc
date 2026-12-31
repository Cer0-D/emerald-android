/* Part of 3ds_bottom_ui.c: the naming screen's keyboard (included after 3ds_bottom_game.inc). */

#include "3ds_naming_kana.h"

/* ------------------------------------------------------------------------ */
/* The naming screen                                                        */
/* ------------------------------------------------------------------------ */

/*
 * The keyboard of the player's name, a Pokémon's nickname, a box's name and
 * Walda's phrase (naming_screen.c): over the whole screen, with the
 * player's or the Pokémon's own picture. What the keys write, the question,
 * the limits and the pages are the game's (CtrNamingView); a tap is the
 * event the key would give (CtrNaming_NativeTap).
 */
enum
{
    HIT_NAME_KEY = 0,           /* + row * NAME_KEY_COLS + column */
    HIT_NAME_TAB = HIT_ROW,     /* + 0..2: the pages in the order shown */
    HIT_NAME_BACK = HIT_ROW + 4,
    HIT_NAME_OK,
    HIT_NAME_MSG,
    HIT_NAME_CELL = HIT_ACTION, /* + the text's character cell */
};

#define NAME_KEY_COLS CTR_NAMING_COLS
_Static_assert(CTR_NAMING_ROWS * NAME_KEY_COLS <= HIT_NAME_TAB, "naming key hits must fit below tab hits");
/*
 * Over the whole canvas, however tall: the rows past the 3DS's 240 go to the
 * plates (VIEW_EX), most of them to the keys. In a single screen's window
 * (sMw) the same plates in two columns: the question, the text, the tabs and
 * the keys; beside them the picture, and the buttons in step with the keys'
 * rows. What each button of the console does is in the window's foot.
 */
#define NAME_BY(win, bottom) (sMw ? (win) : (bottom))
#define NAME_PORTRAIT_X NAME_BY(AREA_X + AREA_W - 70, 8)
#define NAME_PORTRAIT_Y NAME_BY(HEAD_Y, 16)
#define NAME_PORTRAIT_W NAME_BY(70, 76)
#define NAME_PORTRAIT_H NAME_BY(82, 76 + VIEW_EX(10))
#define NAME_TITLE_X NAME_BY(AREA_X, 90)
#define NAME_TITLE_W NAME_BY(212, 222 + LAY_WIDE)
#define NAME_TITLE_H NAME_BY(HEAD_H, 26 + VIEW_EX(2))
#define NAME_ENTRY_Y (NAME_PORTRAIT_Y + NAME_TITLE_H + NAME_BY(4, 6))
#define NAME_ENTRY_H NAME_BY(32, NAME_PORTRAIT_Y + NAME_PORTRAIT_H - NAME_ENTRY_Y)
#define NAME_TABS_X NAME_BY(AREA_X, 8)
#define NAME_TABS_W NAME_BY(212, 304 + LAY_WIDE)
#define NAME_TABS_Y NAME_BY(75, NAME_PORTRAIT_Y + NAME_PORTRAIT_H + 6)
#define NAME_TABS_H NAME_BY(18, 18 + VIEW_EX(4))
#define NAME_KEYS_Y (NAME_TABS_Y + NAME_TABS_H + NAME_BY(5, 5 + VIEW_EX(1)))
/* The keys are squares, as far apart across as down: this size, or what fits
 * the room when a page has more than eight across. A wider canvas has no more
 * rows for larger squares: its keys are wider than tall, by up to a half. */
#define NAME_KEY_MORE min(LAY_WIDE / 9, NAME_KEY_S / 2)
#define NAME_KEY_S NAME_BY(23, 23 + VIEW_EX(5))
#define NAME_KEY_GAP NAME_BY(4, 3 + VIEW_EX(1))
#define NAME_KEYS_H (CTR_NAMING_ROWS * (NAME_KEY_S + NAME_KEY_GAP) - NAME_KEY_GAP)
/* The strip a screen with no dock ends in (NameBackdrop); the naming screen's
 * is lower, under its last plates' shadow. */
#define DOCKLESS_FOOT_H 16
#define NAME_FOOT_H (16 - VIEW_EX(8))
#define NAME_KEYS_X NAME_BY(AREA_X, 8)
#define NAME_KEYS_W NAME_BY(212, 252 + LAY_WIDE * 3 / 4)
#define NAME_BUTTONS_X NAME_BY(NAME_PORTRAIT_X, 266 + LAY_WIDE * 3 / 4)
#define NAME_BUTTONS_W NAME_BY(NAME_PORTRAIT_W, 312 + LAY_WIDE - NAME_BUTTONS_X)
#define NAME_BUTTON_H ((NAME_KEYS_H - NAME_KEY_GAP) / 2)
#define NAME_MSG_X NAME_BY(AREA_X, 8)
#define NAME_MSG_W NAME_BY(AREA_W, 304 + LAY_WIDE)
/* The line under a character, from the entry's foot. */
#define NAME_LINE_UP NAME_BY(9, 14)

/* The pages as the tabs show them: the game's page numbers (0 symbols, 1 upper, 2 lower). */
#define NAME_TABS 3
static const u8 sNameTabPages[NAME_TABS] = {1, 2, 0};
_Static_assert(CTR_NAMING_ROWS * NAME_KEY_COLS + CTR_NAMING_TEXT + NAME_TABS + 2 <= ARRAY_COUNT(sHits),
               "hit regions must fit the widest naming screen, including DEL and OK");

/* The page the game's own page button turns to: the next of its one-way cycle. */
static u8 NameNextPage(u8 page)
{
    return (page + 1) % NAME_TABS;
}

/* The tab that shows a page. */
static u8 NameTabOfPage(u8 page)
{
    for (u8 i = 0; i < NAME_TABS; ++i)
        if (sNameTabPages[i] == page)
            return i;
    return 0;
}

static const u8 *NameOne(u8 ch)
{
    static u8 text[2];

    text[0] = ch;
    text[1] = EOS;
    return text;
}

static const u8 *NameTabLabel(u8 page)
{
    switch (page)
    {
    case 1: return Ascii(CTR_TEXT("ABC", "ABC", "ABC", "ABC", "ABC", "ABC", "ア"));
    case 2: return Ascii(CTR_TEXT("abc", "abc", "abc", "abc", "abc", "abc", "あ"));
    }
    return Ascii(CTR_TEXT("123 !?", "123 !?", "123 !?", "123 !?", "123 !?", "123 !?", "1 ?"));
}

/* The player's or Pokémon's picture on its cream panel; the box and Walda's father have no picture of their own. */
static void DrawNamePortrait(const ViewState *s)
{
    const struct CtrNamingView *v = &s->nm;
    int oy = Plate(NAME_PORTRAIT_X, NAME_PORTRAIT_Y, NAME_PORTRAIT_W, NAME_PORTRAIT_H, sCreamPlate, PLATE_STATE_NORMAL);
    int px = NAME_PORTRAIT_X + (NAME_PORTRAIT_W - 64) / 2, py = oy + (NAME_PORTRAIT_H - 64) / 2 - 2;

    switch (v->use)
    {
    case NAMING_SCREEN_PLAYER:
    {
        int g = v->species == FEMALE ? 1 : 0;

        if (sRes.trainerPic[g])
            DrawSprite(sRes.trainerPic[g], 8, 8, px, py, sRes.trainerPicPal[g].c);
        break;
    }
    case NAMING_SCREEN_CAUGHT_MON:
    case NAMING_SCREEN_NICKNAME:
    {
        int slot = v->species ? FrontPic(v->species, FALSE) : -1;

        if (slot >= 0)
            DrawSprite(sFronts[slot].tiles, 8, 8, px, py, sFronts[slot].pal.c);
        break;
    }
    case NAMING_SCREEN_BOX:
        FillRect(px + 8, py + 14, 48, 36, PackRgb(22, 28, 38));
        FillRect(px + 10, py + 16, 44, 32, PackRgb(122, 176, 240));
        FillRect(px + 10, py + 16, 44, 9, PackRgb(168, 208, 255));
        FillRect(px + 24, py + 32, 16, 5, PackRgb(252, 245, 234));
        break;
    default:
        /* Walda's father, as the game shows him: a man's silhouette. */
        FillRect(px + 22, py + 10, 20, 20, PackRgb(244, 208, 168));
        FillRect(px + 14, py + 32, 36, 28, PackRgb(106, 138, 208));
        break;
    }
}

/* "3/7": the characters in the text and how many it takes. */
static const u8 *NameCount(const struct CtrNamingView *v)
{
    static u8 text[12];
    u8 n = 0, *end;

    for (u8 i = 0; i < v->maxChars && i < CTR_NAMING_TEXT; ++i)
        if (v->text[i] != EOS)
            ++n;
    end = ConvertIntToDecimalStringN(text, n, STR_CONV_MODE_LEFT_ALIGN, 2);
    *end++ = CHAR_SLASH;
    ConvertIntToDecimalStringN(end, v->maxChars, STR_CONV_MODE_LEFT_ALIGN, 2);
    return text;
}

static void DrawNameTitle(const ViewState *s)
{
    const struct CtrNamingView *v = &s->nm;
    int oy = Plate(NAME_TITLE_X, NAME_PORTRAIT_Y, NAME_TITLE_W, NAME_TITLE_H, sEmerald, PLATE_STATE_NORMAL);
    int end = TextIn(v->title, NAME_TITLE_X, oy, NAME_TITLE_W - 48, NAME_TITLE_H, &sNormal, 'l', STYLE_WHITE, 8);

    if ((v->use == NAMING_SCREEN_CAUGHT_MON || v->use == NAMING_SCREEN_NICKNAME) && end < NAME_TITLE_X + NAME_TITLE_W - 52)
        GenderSign(end + 3, TextY(oy, NAME_TITLE_H, &sSmall), v->gender);
    FillRect(NAME_TITLE_X + NAME_TITLE_W - 46, oy + 5, 38, NAME_TITLE_H - 10, PackRgb(16, 56, 44));
    TextIn(NameCount(v), NAME_TITLE_X + NAME_TITLE_W - 46, oy, 38, NAME_TITLE_H, &sSmall, 'c', STYLE_WHITE, 0);
}

/* The text: a cell for each character it can take, the one the next key writes in marked. */
static void DrawNameEntry(const ViewState *s, bool8 hit)
{
    const struct CtrNamingView *v = &s->nm;
    int oy = Plate(NAME_TITLE_X, NAME_ENTRY_Y, NAME_TITLE_W, NAME_ENTRY_H, sCreamPlate, PLATE_STATE_NORMAL);
    int max = v->maxChars < CTR_NAMING_TEXT ? v->maxChars : CTR_NAMING_TEXT;
    int cw = (NAME_TITLE_W - 16) / (max ? max : 1), x0;
    u16 line = PackRgb(150, 140, 126), caret = PackRgb(255, 120, 40);

    if (cw > 26 + LAY_WIDE / 16)
        cw = 26 + LAY_WIDE / 16;
    x0 = NAME_TITLE_X + (NAME_TITLE_W - cw * max) / 2;
    for (int i = 0; i < max; ++i)
    {
        int cx = x0 + i * cw, cy = oy + NAME_BY(3, 6);

        if (v->text[i] != EOS)
            TextIn(NameOne(v->text[i]), cx, cy, cw, NAME_ENTRY_H - NAME_LINE_UP - NAME_BY(4, 8), &sNormal, 'c', STYLE_INK, 0);
        FillRect(cx + 2, oy + NAME_ENTRY_H - NAME_LINE_UP, cw - 4, i == v->caret ? 3 : 2, i == v->caret ? caret : line);
        if (i == v->caret)
            FillRect(cx + cw / 2 - 2, oy + NAME_BY(3, 4), 5, 2, caret);
        if (hit)
            AddHit(cx, NAME_ENTRY_Y, cw, NAME_ENTRY_H, HIT_NAME_CELL + i);
    }
}

/*
 * The tabs: the page shown is lit. The game's cursor on its page button (the
 * buttons' column, first row) is on the tab of the page that button turns to.
 * `live`: the keys take taps and show a press and the cursor; `hit`: they have
 * their zones (also while the keyboard is busy, for a part redraw to find them).
 */
static void DrawNameTabs(const ViewState *s, bool8 live, bool8 hit)
{
    const struct CtrNamingView *v = &s->nm;
    int gap = 4, rowX = NAME_TABS_X, rowW = NAME_TABS_W, w, x0;
    bool8 onPageButton = live && v->cursorX == v->cols && v->cursorY == 0;

    TabKeys(NAME_TABS_Y, NAME_TABS_H, &rowX, &rowW);
    w = (rowW - (NAME_TABS - 1) * gap) / NAME_TABS;
    x0 = rowX + (rowW - (NAME_TABS * w + (NAME_TABS - 1) * gap)) / 2;

    for (int i = 0; i < NAME_TABS; ++i)
    {
        int x = x0 + i * (w + gap), oy;
        bool8 on = v->page == sNameTabPages[i], pressed = live && s->pressed == HIT_NAME_TAB + i;
        bool8 focus = onPageButton && sNameTabPages[i] == NameNextPage(v->page);

        oy = Plate(x, NAME_TABS_Y, w, NAME_TABS_H, on || pressed ? sEmerald : sCreamPlate,
                   pressed ? PLATE_STATE_PRESSED : focus ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
        TextIn(NameTabLabel(sNameTabPages[i]), x, oy, w, NAME_TABS_H, &sSmall, 'c', on || pressed ? STYLE_WHITE : STYLE_INK, 2);
        if (hit)
            AddHit(x, NAME_TABS_Y, w, NAME_TABS_H, HIT_NAME_TAB + i);
    }
}

/*
 * The keys of the page, square and evenly spaced, centred in the room the
 * buttons leave: the game's gaps between groups of letters are left out, but
 * for a Japanese row's space. Its widest page (kana, past twelve columns) has
 * no room for squares: narrow keys of the full height.
 */
static void DrawNameKeys(const ViewState *s, bool8 live, bool8 hit)
{
    const struct CtrNamingView *v = &s->nm;
    int cols = v->cols;
    bool8 kana = cols > 12;
    struct CtrNamingKeys keys;
    int h, y0;

    CtrNaming_LayoutKeys(v->spacer, 0, cols, NAME_KEYS_X, NAME_KEYS_W, kana ? 2 : NAME_KEY_GAP, NAME_KEY_S + NAME_KEY_MORE, &keys);
    h = kana ? NAME_KEY_S : min(keys.width, NAME_KEY_S);
    y0 = NAME_KEYS_Y + (NAME_KEYS_H - (CTR_NAMING_ROWS * (h + NAME_KEY_GAP) - NAME_KEY_GAP)) / 2;
    for (int r = 0; r < CTR_NAMING_ROWS; ++r)
    {
        int y = y0 + r * (h + NAME_KEY_GAP);

        for (int c = 0; c < cols; ++c)
        {
            u8 ch = v->keys[r][c], id = HIT_NAME_KEY + r * NAME_KEY_COLS + c;
            bool8 pressed = live && s->pressed == id, focus = live && v->cursorX == c && v->cursorY == r, blank = ch == CHAR_SPACE;
            int oy, x = keys.x[c];

            /* A column with no key, or a place the game's text gives no character. */
            if (x < 0 || ch == EOS)
                continue;
            oy = Plate(x, y, keys.width, h, pressed ? sEmerald : blank ? sGroupOff : sCreamPlate,
                       pressed ? PLATE_STATE_PRESSED : focus ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
            if (blank)
                FillRect(x + (keys.width - 10) / 2, oy + h - 8, 10, 2, PackRgb(150, 156, 166));
            else if (CtrNaming_IsKanaMark(ch))
            {
                int cx = x + keys.width / 2, cy = oy + h / 2;
                u16 ink = pressed ? PackRgb(255, 255, 255) : PackRgb(31, 49, 47);

                if (ch == CTR_NAMING_DAKUTEN)
                {
                    for (int i = 0; i < 3; ++i)
                    {
                        FillRect(cx - 5 + i, cy - 2 + i, 2, 2, ink);
                        FillRect(cx + i, cy - 2 + i, 2, 2, ink);
                    }
                }
                else
                {
                    FillRect(cx - 2, cy - 3, 4, 1, ink);
                    FillRect(cx - 3, cy - 2, 1, 4, ink);
                    FillRect(cx + 2, cy - 2, 1, 4, ink);
                    FillRect(cx - 2, cy + 2, 4, 1, ink);
                }
            }
            else
                TextIn(NameOne(ch), x, oy, keys.width, h, &sNormal, 'c',
                       pressed ? STYLE_WHITE : ch == CHAR_MALE ? STYLE_MALE : ch == CHAR_FEMALE ? STYLE_FEMALE : STYLE_INK, 0);
            if (hit)
                AddHit(x, y, keys.width, h, id);
        }
    }
}

static void DrawNameButtons(const ViewState *s, bool8 live, bool8 hit)
{
    const struct CtrNamingView *v = &s->nm;
    int h = NAME_BUTTON_H, y = NAME_KEYS_Y + h + NAME_KEY_GAP, oy;
    bool8 onButtons = live && v->cursorX == v->cols;

    oy = Plate(NAME_BUTTONS_X, NAME_KEYS_Y, NAME_BUTTONS_W, h, sRedPlate,
               live && s->pressed == HIT_NAME_BACK ? PLATE_STATE_PRESSED : onButtons && v->cursorY == 1 ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
    TextIn(Ascii(CTR_TEXT("DEL", "BORRAR", "EFFACER", "CANC.", "APAGAR", "LÖSCHEN", "けす")), NAME_BUTTONS_X, oy,
           NAME_BUTTONS_W, h, &sSmall, 'c', STYLE_WHITE, 2);
    oy = Plate(NAME_BUTTONS_X, y, NAME_BUTTONS_W, h, sEmerald,
               live && s->pressed == HIT_NAME_OK ? PLATE_STATE_PRESSED : onButtons && v->cursorY == 2 ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
    TextIn(Ascii("OK"), NAME_BUTTONS_X, oy, NAME_BUTTONS_W, h, &sNormal, 'c', STYLE_WHITE, 2);
    if (hit)
    {
        AddHit(NAME_BUTTONS_X, NAME_KEYS_Y, NAME_BUTTONS_W, h, HIT_NAME_BACK);
        AddHit(NAME_BUTTONS_X, y, NAME_BUTTONS_W, h, HIT_NAME_OK);
    }
}

/* No dock on these screens: its band gives way to the backdrop carried on under
 * the picture, and the screen ends in a strip of its own, `foot` rows of it. */
static void DocklessBackdrop(int foot)
{
    int y0 = sClipY0 > MENU_BAND_Y ? sClipY0 : MENU_BAND_Y;

    /* Plates made ahead (WarmScreens) draw nothing: the canvas is the shown screen's. */
    if (sPlateWarm)
        return;
    /* The band's own rows, drawn without the dock (menu.bin's second element),
     * in the part being drawn: its rows are the ones that belong there, so no
     * part of the backdrop is drawn twice and its lattice stays in step. */
    if (y0 < sClipY1)
        for (int x = sClipX0; x < sClipX1; ++x)
            memcpy(sDst + x * H + (H - sClipY1), sMenuBand + x * MENU_BAND_ROWS + (H - sClipY1),
                   (sClipY1 - y0) * sizeof(u16));
    FillRect(0, H - foot, W, foot, PackRgb(18, 52, 40));
    FillRect(0, H - foot, W, 1, PackRgb(160, 224, 184));
}

static void NameBackdrop(void)
{
    DocklessBackdrop(DOCKLESS_FOOT_H);
}

/*
 * The keys take taps, show a press and the cursor, only in KEYS. Busy (a page
 * turning, the cursor on its way to OK, the screen coming in or going out)
 * draws them as they will be with their zones: the change to KEYS is the cursor
 * and nothing else, a part of the screen (NamingDirty); NamingTap lets no tap
 * through meanwhile.
 */
/*
 * Nothing to touch here: a screen of the game's that runs on the top screen alone, or one of those drawn
 * here between two of its questions. The backdrop every such screen has, darkened, so it reads as not in
 * use; it brightens where there is something to answer. Drawn when the screen changes, never each frame.
 */
static void IdleBackdrop(void)
{
    NameBackdrop();
    ShadeRect(0, 0, W, H);
}

static void DrawGameNaming(const ViewState *s)
{
    const struct CtrNamingView *v = &s->nm;
    bool8 live = v->state == CTR_NAMING_VIEW_KEYS;
    bool8 hit = live || v->state == CTR_NAMING_VIEW_BUSY;

    /* Not made yet (its question is not printed): as any screen with nothing to touch. */
    if (v->state == CTR_NAMING_VIEW_NONE)
    {
        if (!sMw)               /* the window is not up yet (WindowFrame) */
            IdleBackdrop();
        return;
    }
    if (!sMw)
        DocklessBackdrop(NAME_FOOT_H);
    DrawNamePortrait(s);
    DrawNameTitle(s);
    DrawNameEntry(s, hit);
    DrawNameTabs(s, live, hit);
    if (v->state == CTR_NAMING_VIEW_MESSAGE)
    {
        /* "Sent to the PC": the keyboard gives way to what the game says; a tap goes on. */
        int oy = Plate(NAME_MSG_X, NAME_KEYS_Y, NAME_MSG_W, NAME_KEYS_H, sCreamPlate, PLATE_STATE_NORMAL);

        TextLines(v->msg, NAME_MSG_X + 12, oy + 10, NAME_MSG_W - 24, 16, 4, &sNormal, STYLE_INK, TRUE);
        AddHit(NAME_MSG_X, NAME_KEYS_Y, NAME_MSG_W, NAME_KEYS_H, HIT_NAME_MSG);
        return;
    }
    DrawNameKeys(s, live, hit);
    DrawNameButtons(s, live, hit);
}

/* A tap on a zone, as the event it is for the game. */
static void NamingTap(u8 id)
{
    /* Busy keys have their zones, for the part redraw, and take no tap. */
    if (sShown.nm.state == CTR_NAMING_VIEW_BUSY || sShown.nm.state == CTR_NAMING_VIEW_NONE)
        return;
    if (id < HIT_NAME_KEY + CTR_NAMING_ROWS * NAME_KEY_COLS)
        CtrNaming_NativeTap(CTR_NAMING_TAP_KEY, id % NAME_KEY_COLS, id / NAME_KEY_COLS | sShown.nm.page << 4);
    else if (id >= HIT_NAME_TAB && id < HIT_NAME_TAB + NAME_TABS)
        CtrNaming_NativeTap(CTR_NAMING_TAP_PAGE, sNameTabPages[id - HIT_NAME_TAB], 0);
    else if (id == HIT_NAME_BACK)
        CtrNaming_NativeTap(CTR_NAMING_TAP_BACK, 0, 0);
    else if (id == HIT_NAME_OK)
        CtrNaming_NativeTap(CTR_NAMING_TAP_OK, 0, 0);
    else if (id == HIT_NAME_MSG)
        CtrNaming_NativeTap(CTR_NAMING_TAP_MESSAGE, 0, 0);
    else if (id >= HIT_NAME_CELL && id < HIT_NAME_CELL + CTR_NAMING_TEXT)
        CtrNaming_NativeTap(CTR_NAMING_TAP_CELL, id - HIT_NAME_CELL, 0);
}
