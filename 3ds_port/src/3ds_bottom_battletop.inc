/* Part of 3ds_bottom_ui.c: the battle menus of a device with one screen. */

/* ------------------------------------------------------------------------ */
/* The single screen's battle menus                                         */
/* ------------------------------------------------------------------------ */

/*
 * With one screen the battle's menus were the game's own, the GBA's windows.
 * With NEW SINGLE-SCREEN MENUS on they are the bottom screen's buttons, small
 * (gen_battle_art.py's TOP_SHAPES), in two rows at the right of the
 * text box, which ends short of them meanwhile: FIGHT, the quick ball beside it when there is one, and BAG, POKéMON
 * and RUN under them; the four moves, or the targets, two by two. The
 * question stays in the text box, left of them, as it does with two screens.
 *
 * The controllers ask for them and read their buttons as they do for the
 * bottom screen's (CtrBattleMenu_*Input), in the same places (sActionRow).
 * There is no touch, and no CANCEL plate: B goes back.
 *
 * A YES/NO question of the battle's (CtrBattle_YesNoTouch) has its two answers
 * there too, one over the other in the same rows: the bottom screen's buttons
 * for it (DrawFieldMenu), beside a longer text box. The evolution scene's are
 * over the whole text box (3ds_bottom_choices.inc).
 */
#define BT_MARGIN 6             /* room left of and over the plates for ring and shadow */
#define BT_SIDE 4               /* and right of them, the screen's edge */
#define BT_FOOT 3               /* under the last row, the screen's edge */
#define BT_W 204
#define BT_GAP 3
#define BT_ROW_GAP 2
#define BT_PIC_W (BT_MARGIN + BT_W + BT_SIDE)
#define BT_PIC_H (BT_MARGIN + 2 * TOP_PLATE_H + BT_ROW_GAP + BT_FOOT)
#define BT_ROW(r) (BT_MARGIN + (r) * (TOP_PLATE_H + BT_ROW_GAP))
#define BT_BALL_X (BT_MARGIN + BT_W - TOP_BALL_W)
#define BT_MOVE_X(i) (BT_MARGIN + ((i) & 1) * (BT_W - TOP_MOVE_W))
#define BT_LINE 21              /* a move's lower half, its middle */
#define BT_YESNO_W 100
#define BT_YESNO_PIC_W (BT_MARGIN + BT_YESNO_W + BT_SIDE)
/* Between two menus nothing is asked for a few frames: the last one stays,
 * unless the text box has something to say. */
#define BT_HOLD 14

/* What the text box has beside its text while it ends short of the plates:
 * its two sides, the gap to them, and the columns a screen may cut. */
#define BT_BOX_EDGES 34

/* The question, two lines on the GBA for its half of the screen: in one where
 * the shortened text box has the room. */
static void BattleTopPrompt(u8 *prompt)
{
    u8 line[64];
    int i;

    for (i = 0; i < (int)sizeof(line) - 1 && prompt[i] != EOS; ++i)
        line[i] = prompt[i] == CHAR_NEWLINE ? CHAR_SPACE : prompt[i];
    line[i] = EOS;
    if (GetStringWidth(FONT_NORMAL, line, 0) <= CTR_GAME_WIDTH - BT_W - BT_BOX_EDGES)
        StringCopy(prompt, line);
}

/*
 * A question answered with YES or NO, before it is printed: its last page (the
 * trainer's next Pokémon is told before it) on one line, if the message's
 * window, narrower than its box, has the room for it.
 */
#define BT_MESSAGE_W (26 * 8 - 1)
void CtrBattleMenu_YesNoPrompt(u8 *text)
{
    u8 line[128], *page = text;
    int n = 0;

    if (!CtrBottom_NewMenus())
        return;
    for (u8 *c = text; *c != EOS; ++c)
        if (*c == CHAR_PROMPT_CLEAR || *c == CHAR_PROMPT_SCROLL)
            page = c + 1;
    for (; page[n] != EOS && n < (int)sizeof(line) - 1; ++n)
        line[n] = page[n] == CHAR_NEWLINE ? CHAR_SPACE : page[n];
    line[n] = EOS;
    if (page[n] == EOS && GetStringWidth(FONT_NORMAL, line, 0) <= BT_MESSAGE_W)
        StringCopy(page, line);
}

static u32 sBattleTopPic[BT_PIC_W * BT_PIC_H];

typedef bool8 (*OverlayDraw)(const void *v);

/*
 * A picture with its transparency, from helpers that only know how to draw
 * over something: drawn over black and over white, what differs is what
 * shows through. Over black is also the colour times the alpha.
 */
static bool8 OverlayPicture(OverlayDraw draw, const void *v, u32 *pic, int w, int h)
{
    static u16 canvas[W_MAX * H_MAX];
    u16 *dst = sDst;
    int ox = sOX, oy = sOY, cx0 = sClipX0, cy0 = sClipY0, cx1 = sClipX1, cy1 = sClipY1;
    bool8 whole = TRUE;

    sDst = canvas;
    sOX = sOY = 0;
    sClipX0 = sClipY0 = 0;
    sClipX1 = w;
    sClipY1 = h;
    for (int pass = 0; pass < 2; ++pass)
    {
        FillRect(0, 0, w, h, pass ? 0xFFFF : 0);
        whole = draw(v) && whole;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                Rgb c = RgbOf(canvas[x * H + H - 1 - y]);
                u32 *p = &pic[y * w + x];

                if (pass == 0)
                    *p = (u32)c.r | (u32)c.g << 8 | (u32)c.b << 16;
                else
                {
                    int through = c.g - (int)((*p >> 8) & 0xFF);

                    *p |= (u32)(255 - (through < 0 ? 0 : through > 255 ? 255 : through)) << 24;
                }
            }
    }
    sDst = dst;
    sOX = ox;
    sOY = oy;
    sClipX0 = cx0;
    sClipY0 = cy0;
    sClipX1 = cx1;
    sClipY1 = cy1;
    return whole;
}

static int BattleTopPlate(u8 id, int x, int y, int w, Rgb colour, bool8 here, u8 blink)
{
    return DrawBattlePlate(id, x, y, w, TOP_PLATE_H, colour, here ? BTA_FOCUS : BTA_NORMAL, blink, HIT_NONE);
}

static void BattleTopActions(const ViewState *s)
{
    static const Rgb hues[4] = {{230, 52, 56}, {240, 178, 36}, {36, 172, 96}, {40, 112, 226}};
    bool8 ball = !s->safari && s->quickBall != ITEM_NONE;
    int w = ball ? TOP_FIGHT_W_WIDE : TOP_FIGHT_W_FULL, x = BT_MARGIN, oy;
    Rgb dark = PLATE_DARK(sHueFight), shadow = PLATE_SHADOW(sHueFight);
    const u8 *label = ActionLabel(s->safari, 0);

    oy = BattleTopPlate(ball ? BTA_TOP_FIGHT_WIDE : BTA_TOP_FIGHT_FULL, x, BT_ROW(0), w, sHueFight, s->cursor == 0, s->blink);
    if (s->safari)
    {
        DrawItemIcon(ITEM_SAFARI_BALL, x + w / 2 - 40, oy + 1);
        DrawSmoothStr(&sNormal, label, x + w / 2 - 12, oy + 3, 6, sCream, dark, &shadow);
        DrawSmoothStr(&sNormal, Times(s->safariBalls), x + w - 40, oy + 6, 4, sWhite, dark, NULL);
    }
    else
        DrawSmoothStr(&sNormal, label, x + (w + 30) / 2 - SmoothInkWidth(&sNormal, label, 6) / 2, oy + 3, 6, sCream, dark, &shadow);
    if (ball)
    {
        const u8 *times = Times(s->quickBallCount);

        dark = PLATE_DARK(sHueBall);
        shadow = PLATE_SHADOW(sHueBall);
        x = BT_BALL_X;
        oy = BattleTopPlate(BTA_TOP_BALL, x, BT_ROW(0), TOP_BALL_W, sHueBall, s->cursor == 4, s->blink);
        DrawItemIconShadow(s->quickBall, x + 6, oy + 3);
        DrawItemIcon(s->quickBall, x + 5, oy + 1);
        DrawSmoothStr(&sNormal, times, x + TOP_BALL_W - 8 - SmoothInkWidth(&sNormal, times, 4), oy + 6, 4, sCream, dark, &shadow);
    }
    x = BT_MARGIN;
    for (int k = 0; k < 3; ++k)
    {
        static const struct { u8 plate, w; } looks[4] = {
            {0, 0}, {BTA_TOP_BAG, TOP_BAG_W}, {BTA_TOP_MON, TOP_MON_W}, {BTA_TOP_RUN, TOP_RUN_W}};
        int idx = sActionRow[k];
        u8 icon = idx == 3 ? BTA_TOP_ICON_RUN : idx == 1 ? (s->safari ? BTA_TOP_ICON_BLOCK : BTA_TOP_ICON_BAG)
                : s->safari ? BTA_TOP_ICON_NEAR : BTA_TOP_ICON_MON;

        oy = BattleTopPlate(looks[idx].plate, x, BT_ROW(1), looks[idx].w, hues[idx], s->cursor == idx, s->blink);
        DrawBta(icon, x, oy, hues[idx], hues[idx]);
        DrawSmoothStr(&sNormal, ActionLabel(s->safari, idx), x + 6, oy + 6, 4, PLATE_DARK(hues[idx]), sCream, NULL);
        x += looks[idx].w + BT_GAP;
    }
}

static void BattleTopMoves(const ViewState *s)
{
    for (int i = 0; i < MAX_MON_MOVES; ++i)
    {
        int x = BT_MOVE_X(i), y = BT_ROW(i >> 1), oy;
        u16 move = s->moves4.moves[i], fg, sh;
        const struct BattleMove *data = &gBattleMoves[move];
        bool8 split = MoveSplitEnabled();
        Rgb colour, dark, shadow;
        u8 text[20];

        if (move == MOVE_NONE)
        {
            BattleTopPlate(BTA_TOP_MOVE, x, y, TOP_MOVE_W, sHueEmpty, FALSE, 0);
            continue;
        }
        colour = data->type < NUMBER_OF_MON_TYPES ? sTypeColour[data->type] : sHueEmpty;
        dark = PLATE_DARK(colour);
        shadow = PLATE_SHADOW(colour);
        oy = BattleTopPlate(BTA_TOP_MOVE, x, y, TOP_MOVE_W, colour, s->cursor == i, s->blink);
        DrawSmoothStr(&sNormal, gMoveNames[move], x + 7, oy, 4, sWhite, dark, &shadow);
        DrawTypeIcon(data->type, x + 5, oy + BT_LINE - 8);
        if (split)
            DrawCategoryIcon(move, x + 37, oy + BT_LINE - 8);
        /* No room for "PP" beside the category. */
        text[0] = EOS;
        if (!split)
            StringCopy(text, gText_MoveInterfacePP);
        StringAppend(text, Number(s->moves4.currentPp[i], 2, STR_CONV_MODE_RIGHT_ALIGN));
        StringAppend(text, gText_Slash);
        StringAppend(text, Number(s->moves4.maxPp[i], 2, STR_CONV_MODE_RIGHT_ALIGN));
        PpColours(s->moves4.currentPp[i], s->moves4.maxPp[i], &fg, &sh);
        DrawStrRight(&sSmall, text, x + TOP_MOVE_W - (split ? 3 : 7), oy + BT_LINE - 7, fg, sh);
    }
}

/* As TargetBody: the opponents above in red, the player's side below in blue,
 * grey the one the move cannot reach; name, level and HP. */
static void BattleTopTargets(const ViewState *s)
{
    for (int i = 0; i < MAX_BATTLERS_COUNT; ++i)
    {
        const TargetView *t = &s->targets[i];
        int x = BT_MOVE_X(i), oy;
        Rgb colour = !t->live ? sHueEmpty : i < 2 ? sHueFight : sHueRun;
        Rgb dark = PLATE_DARK(colour), shadow = PLATE_SHADOW(colour);
        u16 dim = PackRgb(dark.r, dark.g, dark.b), faint = PackRgb(200, 200, 204);
        u8 text[8];

        if (!t->species)
            continue;
        oy = BattleTopPlate(BTA_TOP_MOVE, x, BT_ROW(i >> 1), TOP_MOVE_W, colour, t->live && s->cursor == i, s->blink);
        DrawSmoothStr(&sNormal, t->nick, x + 7, oy, 4, sWhite, dark, &shadow);
        text[0] = CHAR_LV;
        StringCopy(text + 1, Number(t->level, 3, STR_CONV_MODE_LEFT_ALIGN));
        DrawStr(&sSmall, text, x + 7, oy + BT_LINE - 7, t->live ? TXT_DARK : dim, t->live ? TXT_LIGHT : faint);
        TargetHpBar(t, x + 34, oy + BT_LINE - 3, TOP_MOVE_W - 42, dim);
    }
}

static bool8 DrawBattleTop(const void *v)
{
    const ViewState *s = v;

    if (s->mode == MODE_BATTLE_ACTION)
        BattleTopActions(s);
    else if (s->mode == MODE_BATTLE_MOVE)
        BattleTopMoves(s);
    else
        BattleTopTargets(s);
    return TRUE;
}

static bool8 DrawBattleYesNo(const void *v)
{
    const u8 *cursor = v;

    for (int i = 0; i < 2; ++i)
    {
        int oy = Plate(BT_MARGIN, BT_ROW(i), BT_YESNO_W, TOP_PLATE_H, i ? sCancelGrey : sSlate,
                       *cursor == i ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);

        TextIn(i ? gText_No : gText_Yes, BT_MARGIN, oy, BT_YESNO_W, TOP_PLATE_H, &sNormal, 'c', STYLE_WHITE, 4);
    }
    return TRUE;
}

/* Every frame: the menu a controller asked for in the last one. */
static void BattleTopFrame(void)
{
    static ViewState now, shown;
    static bool8 up;
    static u8 wait, kind, answer;
    bool8 fresh, icons = sIconBudget;

    if (!gMain.inBattle || !CtrBottom_NewMenus() || sAsked.kind == ASK_EVOLUTION || (!sBta.file && sAsked.kind != ASK_YESNO))
        wait = BT_HOLD;
    else if (sAsked.kind == ASK_YESNO)
    {
        fresh = !up || kind != ASK_YESNO || answer != sAsked.cursor;
        if (fresh)
        {
            ResolveFonts();
            answer = sAsked.cursor;
            OverlayPicture(DrawBattleYesNo, &answer, sBattleTopPic, BT_YESNO_PIC_W, BT_PIC_H);
        }
        kind = ASK_YESNO;
        up = TRUE;
        wait = 0;
        CtrVideo_BattleMenu(sBattleTopPic, BT_YESNO_PIC_W, BT_PIC_H, fresh);
        return;
    }
    else if (sAsked.kind != ASK_NONE)
    {
        Snapshot(&now, sAsked.kind == ASK_ACTION ? MODE_BATTLE_ACTION : sAsked.kind == ASK_MOVE ? MODE_BATTLE_MOVE
                       : MODE_BATTLE_TARGET, HIT_NONE);
        fresh = !up || kind == ASK_YESNO || memcmp(&now, &shown, sizeof(now)) != 0;
        if (fresh)
        {
            ResolveFonts();
            sIconBudget = TRUE;
            OverlayPicture(DrawBattleTop, &now, sBattleTopPic, BT_PIC_W, BT_PIC_H);
            sIconBudget = icons;
            shown = now;
        }
        kind = sAsked.kind;
        up = TRUE;
        wait = 0;
        CtrVideo_BattleMenu(sBattleTopPic, BT_PIC_W, BT_PIC_H, fresh);
        return;
    }
    /* Gone at once when a question is answered, and for the bag or the party,
     * which have the scene alone. */
    if (up && (kind == ASK_YESNO || (sSession.active && BattleWindows()) || gPaletteFade.active || IsTextPrinterActive(B_WIN_MSG) || ++wait > BT_HOLD))
    {
        up = FALSE;
        CtrVideo_BattleMenu(NULL, 0, 0, FALSE);
    }
}
