/* Part of 3ds_bottom_ui.c: the game's own choices and long lists over its
 * picture, on a device with one screen (included after 3ds_bottom_battletop.inc,
 * whose OverlayPicture it uses). */

/* ------------------------------------------------------------------------ */
/* The single screen's choices                                              */
/* ------------------------------------------------------------------------ */

/*
 * With NEW SINGLE-SCREEN MENUS on, a menu the game asks with - a script's
 * choice, a yes/no, the PC's, the shop's - is the bottom screen's buttons for
 * it (DrawFieldMenu), small, over the game: where the game would have drawn
 * its window (CtrFieldMenuView.left, .top), a yes/no on the text box's right
 * end, a menu of the PC's in the top left corner, one of several columns at
 * the top, in the middle. The game goes on running it, cursor and all; its
 * own window is taken off the picture (CtrMenu_ShownBelow). There is no
 * CANCEL: B does it, as on the GBA. An entry that only leaves is grey.
 *
 * A script's long list is the bottom screen's rows (DrawFieldList) at the
 * right, its price at the row's end, a bar beside them for where it is.
 *
 * The evolution scene's YES/NO questions have the battle's two plates
 * (DrawBattleYesNo) over the right end of its text box, which stays whole.
 */
#define CH_MARGIN 8             /* room round the plates for ring and shadow */
#define CH_H 24
#define CH_GAP 4
#define CH_EDGE 8               /* from the screen's edge */
#define CH_ROOM 172             /* over the text box */
#define CH_MAX_W (W - 2 * CH_MARGIN)
/* The text box in the field's picture, and in one shown half as large again. */
#define CH_BOX_RIGHT 120
#define CH_BOX_Y 180
#define CH_STAGE_RIGHT 168
#define CH_STAGE_Y 164
/* The battle's text box, the evolution scene's too: its right edge from the
 * screen's, and where the plates over it end. */
#define CH_EVO_RIGHT 8
#define CH_EVO_FOOT 191
#define CL_W 160
#define CL_BAR 10
#define CL_ROW 26
#define CL_BOTTOM 178

typedef struct
{
    struct CtrFieldMenuView fm;
    struct CtrFieldListView fl;
    u8 stage, intro;
} ChoiceView;

/* Nothing else of the bottom screen's is over the game, which is on show. */
static bool8 ChoicesOver(void)
{
    return CtrBottom_NewMenus() && !gMain.inBattle && !sPanelLatch && !sMenuOptions && !CtrStorage_Active()
        && (sShown.mode == MODE_OFF || sShown.mode == MODE_FIELD || sShown.mode == MODE_PAD);
}

/* list_menu.c: a script's list, over the field. */
bool8 CtrList_ShownElsewhere(void)
{
    return gMain.callback2 == CB2_Overworld && ChoicesOver();
}

/* What an entry says, in the language played, is one of the game's words for leaving. */
static bool8 LeavesMenu(const u8 *text)
{
    static const u8 *const words[] = {gText_Cancel, gText_Cancel2, gText_Exit, gText_MenuOptionExit, gText_ShopQuit,
                                      gText_SeeYa, gText_LogOff, gText_TurnOff};
    u8 word[CTR_FM_TEXT];

    if (text[0] == EOS)
        return FALSE;
    for (int i = 0; i < (int)ARRAY_COUNT(words); ++i)
    {
        CopyText(word, sizeof(word), words[i]);
        if (StringCompare(word, text) == 0)
            return TRUE;
    }
    return FALSE;
}

typedef struct
{
    int cols, w, h, pitch, tw, th;
} ChoiceGrid;

static ChoiceGrid ChoicesGrid(const struct CtrFieldMenuView *v)
{
    ChoiceGrid g = {.cols = v->columns > 1 ? v->columns : 1, .w = 84, .pitch = CH_H + CH_GAP};
    int rows = (v->count + g.cols - 1) / g.cols, most;

    for (int i = 0; i < v->count; ++i)
        g.w = max(g.w, StrWidth(&sNormal, v->text[i]) + 22);
    most = (CH_MAX_W - (g.cols - 1) * CH_GAP) / g.cols;
    g.w = min(g.w, most);
    if (rows * g.pitch - CH_GAP > CH_ROOM)
        g.pitch = (CH_ROOM + 2) / rows;
    g.h = min(CH_H, g.pitch - 2);
    g.tw = g.cols * g.w + (g.cols - 1) * CH_GAP;
    g.th = (rows - 1) * g.pitch + g.h;
    return g;
}

static bool8 DrawChoices(const void *view)
{
    const struct CtrFieldMenuView *v = &((const ChoiceView *)view)->fm;
    ChoiceGrid g = ChoicesGrid(v);

    for (int k = 0; k < v->count; ++k)
    {
        /* The ringed one last, over its neighbours. */
        int i = (v->cursor + 1 + k) % v->count;
        int x = CH_MARGIN + i % g.cols * (g.w + CH_GAP), y = CH_MARGIN + i / g.cols * g.pitch, oy;
        bool8 here = i == v->cursor, leaves = v->yesNo ? i != 0 : i == v->count - 1 && LeavesMenu(v->text[i]);

        oy = Plate(x, y, g.w, g.h, v->locked && !here ? sOffGrey : leaves ? sCancelGrey : sSlate,
                   here ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
        TextIn(v->text[i], x, oy, g.w, g.h, &sNormal, 'c', STYLE_WHITE, 4);
    }
    return TRUE;
}

/* Where the game's window is, on this screen. */
static void PlaceChoices(const ChoiceView *view, CtrOverlayPicture *p)
{
    const struct CtrFieldMenuView *v = &view->fm;
    ChoiceGrid g = ChoicesGrid(v);
    int right = view->stage ? CH_STAGE_RIGHT : CH_BOX_RIGHT, foot = view->stage ? CH_STAGE_Y : CH_BOX_Y, x, y = CH_EDGE;

    p->w = g.tw + 2 * CH_MARGIN;
    p->h = g.th + 2 * CH_MARGIN;
    if (view->intro)
    {
        /* BOY and GIRL, beside the professor. */
        p->anchor = 0;
        x = 36 - W / 2;
        y = 56;
    }
    else if (g.cols > 1 || (v->left > 4 && v->left < 15))
    {
        p->anchor = 0;
        x = -g.tw / 2;
    }
    else if (v->left >= 15 && v->top + v->height >= 11)
    {
        p->anchor = 0;
        x = right - g.tw;
        y = max(foot - g.th, CH_EDGE);
    }
    else
    {
        p->anchor = v->left >= 15 ? 1 : -1;
        x = CH_EDGE;
        if (v->top > 2)
            y = max(min(CH_EDGE + (v->top - 1) * 12, foot - 4 - g.th), CH_EDGE);
    }
    p->x = x - CH_MARGIN;
    p->y = y - CH_MARGIN;
}

/* ------------------------------------------------------------------------ */
/* A long list                                                              */
/* ------------------------------------------------------------------------ */

/* A row's name, and the price after the game's own column, if it has one. */
static const u8 *ListRowParts(const u8 *text, u8 *name)
{
    int n = 0;

    while (text[n] != EOS && n < CTR_FM_TEXT - 1
           && !(text[n] == EXT_CTRL_CODE_BEGIN && text[n + 1] == EXT_CTRL_CODE_CLEAR_TO))
    {
        name[n] = text[n];
        ++n;
    }
    name[n] = EOS;
    return text[n] == EXT_CTRL_CODE_BEGIN ? text + n + 3 : NULL;
}

static int ListPlateWidth(const struct CtrFieldListView *v)
{
    int w = CL_W;

    for (int i = 0; i < v->count; ++i)
    {
        u8 name[CTR_FM_TEXT];
        const u8 *price = ListRowParts(v->text[i], name);

        w = max(w, StrWidth(&sNormal, name) + (price ? StrWidth(&sNormal, price) + 12 : 0) + 20);
    }
    return min(w, CH_MAX_W - CL_BAR - 2);
}

static int ListRowPitch(const struct CtrFieldListView *v)
{
    return min(CL_ROW, (CH_ROOM + 2) / max(v->count, 1));
}

static bool8 DrawChoiceList(const void *view)
{
    const struct CtrFieldListView *v = &((const ChoiceView *)view)->fl;
    int w = ListPlateWidth(v), pitch = ListRowPitch(v), h = pitch - 2, room = v->count * pitch - 2, oy;
    int at = v->selected < v->count ? v->selected : v->count - 1;

    for (int k = 0; k < v->count; ++k)
    {
        int i = (at + 1 + k) % v->count, y = CH_MARGIN + i * pitch;
        bool8 header = (v->header >> i) & 1, leaves = v->scroll + i == v->total - 1 && LeavesMenu(v->text[i]);
        u8 name[CTR_FM_TEXT], style = leaves ? STYLE_WHITE : header ? STYLE_GRAY : STYLE_INK;
        const u8 *price = ListRowParts(v->text[i], name);

        oy = Plate(CH_MARGIN, y, w, h, leaves ? sCancelGrey : header ? sGroupOff : sCreamPlate,
                   v->selected == i && !header ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
        TextIn(name, CH_MARGIN, oy, price ? w - StrWidth(&sNormal, price) - 8 : w, h, &sNormal, 'l', style, 8);
        if (price)
            TextIn(price, CH_MARGIN, oy, w, h, &sNormal, 'r', style, 8);
    }
    if (v->total > v->count)
    {
        int th = max(18, room * v->count / v->total), rest = v->total - v->count, x = CH_MARGIN + w + 2;

        Plate(x, CH_MARGIN, CL_BAR, room, sGroupOff, PLATE_STATE_NORMAL);
        Plate(x, CH_MARGIN + (room - th) * min(v->scroll, rest) / rest, CL_BAR, th, sEmerald, PLATE_STATE_NORMAL);
    }
    return TRUE;
}

static void PlaceChoiceList(const struct CtrFieldListView *v, CtrOverlayPicture *p)
{
    int room = v->count * ListRowPitch(v) - 2;

    p->w = ListPlateWidth(v) + 2 * CH_MARGIN + (v->total > v->count ? CL_BAR + 2 : 0);
    p->h = room + 2 * CH_MARGIN;
    p->anchor = 2 * v->left + v->width < 28 ? -1 : 1;
    p->x = 4 - CH_MARGIN;
    p->y = max(CL_BOTTOM - room, CH_EDGE) - CH_MARGIN;
}

/* ------------------------------------------------------------------------ */
/* Every frame                                                              */
/* ------------------------------------------------------------------------ */

static u32 sOverlayPic[W_MAX * H_MAX];
static bool8 ContestBoxesFrame(CtrOverlayPicture *p, bool8 *fresh, bool8 was);

static void ChoicesFrame(void)
{
    static ChoiceView now, shown;
    static enum { OVER_NONE, OVER_CHOICE, OVER_LIST, OVER_CONTEST, OVER_EVOLUTION } up;
    static CtrOverlayPicture pic;
    static u8 answer;
    bool8 over = ChoicesOver(), fresh = FALSE;

    memset(&now, 0, sizeof(now));
    if (over)
    {
        /* Set up behind a fade, or as another screen's last frame was up. */
        if (CtrFieldMenu_GetView(&now.fm) && !now.fm.hidden && now.fm.width)
        {
            CtrFieldMenu_Hide();
            now.fm.hidden = TRUE;
        }
        if (!now.fm.hidden)
            now.fm.count = 0;
        if (!now.fm.count && !(CtrFieldList_GetView(&now.fl) && now.fl.hidden))
            now.fl.count = 0;
        now.stage = gMain.callback2 != CB2_Overworld;
        now.intro = !sInGame && now.fm.left == 3;
    }
    if (sAsked.kind == ASK_EVOLUTION && CtrBottom_NewMenus())
    {
        fresh = up != OVER_EVOLUTION || answer != sAsked.cursor;
        if (fresh)
        {
            ResolveFonts();
            answer = sAsked.cursor;
            pic.pixels = sOverlayPic;
            pic.w = BT_YESNO_PIC_W;
            pic.h = BT_PIC_H;
            pic.margin = BT_MARGIN;
            pic.anchor = 1;
            pic.x = CH_EVO_RIGHT - BT_SIDE;
            pic.y = CH_EVO_FOOT - (BT_PIC_H - BT_FOOT);
            OverlayPicture(DrawBattleYesNo, &answer, sOverlayPic, pic.w, pic.h);
        }
        up = OVER_EVOLUTION;
    }
    else if (ContestBoxesFrame(&pic, &fresh, up == OVER_CONTEST))
        up = OVER_CONTEST;
    else if (now.fm.count || now.fl.count)
    {
        u8 kind = now.fm.count ? OVER_CHOICE : OVER_LIST;

        fresh = up != kind || memcmp(&now, &shown, sizeof(now)) != 0;
        if (fresh)
        {
            ResolveFonts();
            shown = now;
            if (kind == OVER_CHOICE)
                PlaceChoices(&now, &pic);
            else
                PlaceChoiceList(&now.fl, &pic);
            pic.pixels = sOverlayPic;
            pic.margin = CH_MARGIN;
            OverlayPicture(kind == OVER_CHOICE ? DrawChoices : DrawChoiceList, &shown, sOverlayPic, pic.w, pic.h);
        }
        up = kind;
    }
    else
    {
        if (up != OVER_NONE)
            CtrVideo_Overlay(NULL, FALSE);
        up = OVER_NONE;
        return;
    }
    CtrVideo_Overlay(&pic, fresh);
}
