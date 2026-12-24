/* Part of 3ds_bottom_ui.c: a contest on a device with one screen (included
 * after 3ds_bottom_gamewindow.inc): the contestants' boxes over the stage,
 * and the move choice in the menu window. */

/* ------------------------------------------------------------------------ */
/* The boxes                                                                */
/* ------------------------------------------------------------------------ */

/*
 * The bottom screen's boxes (DrawContestBox) made narrow, in a column at the
 * screen's right edge, where the GBA has them, over the stage it leaves
 * (ctr_contest_layout.h); the curtain falls over the column alone. What moves
 * on them is ContestAnimate's.
 */
#define CO_W 144
#define CO_X 9
#define CO_BOX_W 131
#define CO_BOX_H 46
#define CO_Y(row) (6 + (row) * 50)
#define CO_STRIP_Y 207
#define CO_STRIP_H 27

typedef struct
{
    struct CtrContestBoard cb;
    ContestAnim ca;
    u8 icons;               /* the ones loaded */
} ContestBoxesView;

/* A party icon with its first frame's middle at (cx, cy). */
static void MonIconAt(u16 icon, bool8 deoxys, u8 frame, int cx, int cy)
{
    const u8 *first = MonIcon(icon, deoxys), *tiles = frame ? MonIconFrame(icon, deoxys, frame) : first;
    u8 pal = gMonIconPaletteIndices[icon];
    int x0, y0, x1, y1;

    if (!first || pal >= ARRAY_COUNT(sRes.monIconPal))
        return;
    SpriteBox(first, 4, 4, &x0, &y0, &x1, &y1);
    DrawSprite(tiles ? tiles : first, 4, 4, Half(2 * cx - x0 - x1), Half(2 * cy - y0 - y1), sRes.monIconPal[pal].c);
}

static void DrawContestSideBox(const ContestBoxesView *v, int row)
{
    const struct CtrContestBox *b = &v->cb.box[row];
    const ContestAnim *a = &v->ca;
    int x = CO_X, y, end, hearts = 0;
    u8 label[CTR_CONTEST_TRAINER + 2];

    if (!b->species)
        return;
    y = PlateEx(x, CO_Y(row), CO_BOX_W, CO_BOX_H, b->player ? sBoardMint : sBoardYellow,
                a->lit[row] ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL, CB_CREAM - 4, CB_SLOPE, PlateCut(CO_BOX_H), 0);
    MonIconAt(GetIconSpecies(b->species, b->personality), FALSE, a->iconFrame[row], x + 19, y + 20);
    label[0] = CHAR_SLASH;
    StringCopy(label + 1, b->trainer);
    /* The small letters for the Pokemon's too when the trainer's would be cut. */
    end = TextIn(b->nick, x + 38, y + 1, 52, 16,
                 StrWidth(&sNormal, b->nick) + StrWidth(&sSmall, label) > 70 ? &sSmall : &sNormal, 'l', STYLE_INK, 2);
    TextIn(label, end, y + 3, x + 110 - end, 14, &sSmall, 'l', STYLE_GRAY, 0);
    /* Two lines of eight; one line, closer together, over NEXT TURN, which has the second's place. */
    for (int k = 0; k < CTR_CONTEST_BOX_HEARTS; ++k)
        if (b->hearts[k] != CTR_CONTEST_HEART_NONE)
            hearts = k + 1;
    if (!b->nextTurn || hearts <= 8)
        hearts = 0;
    for (int k = 0; k < CTR_CONTEST_BOX_HEARTS; ++k)
        if (b->hearts[k] != CTR_CONTEST_HEART_NONE)
            ContestPopTile(b->hearts[k] == CTR_CONTEST_HEART_RED ? 0x12 : 0x14, &sCr.pal[5],
                           x + 40 + (hearts ? k * 7 * CB_HEART_STEP / (hearts - 1) : k % 8 * CB_HEART_STEP),
                           y + 16 + (hearts ? 0 : k / 8 * 8), k >= a->popFrom[row] ? a->heartAge[row] : CB_POP);
    for (int k = 0; k < b->stars && k < 3; ++k)
        ContestPopTile(0x34, &sCr.pal[2], x + 119 - k * CB_HEART_STEP, y + 32, k == b->stars - 1 ? a->starAge[row] : CB_POP);
    if (b->symbol != CTR_CONTEST_SYMBOL_NONE && sCr.tiles)
    {
        static const u8 first[] = {0, 0x80, 0x84, 0x86, 0x88, 0x82};
        u16 t = first[b->symbol % ARRAY_COUNT(first)];
        int age = a->symbolAge[row], lift = age < 2 ? 2 : age < 4 ? 1 : 0;
        const u16 *pal = age < 2 ? sCr.white.c : sCr.pal[9].c;

        for (int k = 0; k < 4; ++k)
            if ((u32)(t + (k >> 1) * 16 + (k & 1)) < sCr.tileCount)
                DrawTile(sCr.tiles + (t + (k >> 1) * 16 + (k & 1)) * 32, x + 112 + (k & 1) * 8,
                         y + 4 + (k >> 1) * 8 - lift, pal, FALSE, FALSE);
    }
    else
    {
        u16 e = b->player ? PackRgb(104, 176, 112) : PackRgb(196, 182, 64);

        FillRect(x + 113, y + 4, 14, 1, e);
        FillRect(x + 113, y + 19, 14, 1, e);
        FillRect(x + 112, y + 5, 1, 14, e);
        FillRect(x + 127, y + 5, 1, 14, e);
    }
    FillRect(x + 42, y + 37, 52, 1, b->player ? PackRgb(72, 140, 88) : PackRgb(150, 128, 60));
    if (b->slider != CTR_CONTEST_NO_SLIDER)
    {
        int at = b->slider * 52 / CTR_CONTEST_SLIDER_MAX;

        FillRect(x + 42, y + 36, at, 2, PackRgb(248, 120, 120));
        if (sCr.sliderHeart)
            DrawTile(sCr.sliderHeart, x + 38 + at, y + 33, sCr.symPal.c, FALSE, FALSE);
    }
    /* NEXT TURN and its number, over the row under the hearts, as on the GBA. */
    if (b->nextTurn && sCr.nextTurn)
    {
        int k = CB_BADGE_IN - a->badgeAge[row], bx = x + 62 + CB_BADGE_FROM * k * k / (CB_BADGE_IN * CB_BADGE_IN), saved[4];
        const u8 *number = b->nextTurn == CTR_CONTEST_NEXT_RANDOM ? sCr.random
                         : sCr.numbers ? sCr.numbers + (b->nextTurn - 1) * 32 : NULL;

        ClipPush(saved, x + 3, y + 2, x + CO_BOX_W - 3, y + CO_BOX_H - 2);
        for (int i = 0; i < 8; ++i)
        {
            const u8 *tile = i == 6 ? number : sCr.nextTurn + i * 32;

            if (tile)
                DrawTile(tile, bx + i * 8, y + 24, sCr.ntPal.c, FALSE, FALSE);
        }
        ClipPop(saved);
    }
}

/* The appeals as pips, the contest's name and rank. */
static void DrawContestSideStrip(const struct CtrContestBoard *cb)
{
    int oy = Plate(CO_X, CO_STRIP_Y, CO_BOX_W, CO_STRIP_H, sEmerald, PLATE_STATE_NORMAL);

    for (int i = 0; i < cb->rounds && i < 6; ++i)
    {
        bool8 on = i < cb->round;

        FillRect(CO_X + 10 + i * 8, oy + 15, 5, 5, on ? PackRgb(248, 216, 96) : PackRgb(40, 96, 72));
        FillRect(CO_X + 11 + i * 8, oy + 16, 3, 3, on ? PackRgb(255, 244, 176) : PackRgb(24, 70, 52));
    }
    TextIn(sContestNames[cb->category % CONTEST_CATEGORIES_COUNT], CO_X, oy + 1, CO_BOX_W, 12, &sSmall, 'l', STYLE_WHITE, 9);
    TextIn(sContestRanks[cb->rank % ARRAY_COUNT(sContestRanks)], CO_X + 48, oy + 12, CO_BOX_W - 48, 12, &sSmall, 'r',
           STYLE_WHITE, 9);
}

/* The curtain, the column wide: both its edges, and its middle with the emblem. */
static void DrawContestSideCurtain(const ContestBoxesView *v)
{
    int top = v->ca.curtainY;

    if (top <= -CONTEST_CURTAIN_H || !sCr.curtain)
        return;
    for (int x = 0; x < CO_W; ++x)
    {
        int from = x < 8 ? x : x >= CO_W - 8 ? W - CO_W + x : (W - CO_W) / 2 + x;
        const u16 *src = sCr.curtain + from * H;

        for (int y = max(top, 0); y < H && y < top + CONTEST_CURTAIN_H; ++y)
        {
            u16 c = src[H - 1 - (y - top)];

            if (c != CB_CLEAR)
                sDst[x * H + H - 1 - y] = c;
        }
    }
    {
        static ViewState s;     /* the label's own reading of the board */

        s.cb = v->cb;
        s.ca = v->ca;
        TextIn(ContestCurtainLabel(&s), 0, top + CB_EMBLEM_ROW * 8 + 36, CO_W, 16, &sNormal, 'c', STYLE_GOLD, 6);
    }
}

static bool8 DrawContestSide(const void *view)
{
    const ContestBoxesView *v = view;
    int under = v->ca.curtainY + CONTEST_CURTAIN_H;

    for (int row = 0; row < CTR_CONTEST_BOXES; ++row)
        if (CO_Y(row) + CO_BOX_H + 6 > under || !sCr.curtain)
            DrawContestSideBox(v, row);
    DrawContestSideStrip(&v->cb);
    DrawContestSideCurtain(v);
    return TRUE;
}

/* The whole picture is black, or on its way to it or back. */
static bool8 SceneDark(void)
{
    return (gPaletteFade_selectedPalettes & 0xFFFF) == 0xFFFF && gPaletteFade.blendColor == 0
        && (gPaletteFade.active || gPaletteFade.y) && gPaletteFade.y >= 6;
}

/* Of the state last read; not under the move choice's window. */
static bool8 ContestBoxesFrame(CtrOverlayPicture *p, bool8 *fresh, bool8 was)
{
    static ContestBoxesView now, shown;

    if (!CtrBottom_GameWindows() || sState.mode != MODE_PAD || !sState.cb.state || sState.co.state || !sCr.tiles || SceneDark())
        return FALSE;
    memset(&now, 0, sizeof(now));
    now.cb = sState.cb;
    now.ca = sState.ca;
    now.ca.wipe = now.ca.wipeToMoves = 0;
    for (int i = 0; i < CTR_CONTEST_BOXES; ++i)
        now.icons |= MonIconIn(GetIconSpecies(now.cb.box[i].species, now.cb.box[i].personality)) << i;
    *fresh = !was || memcmp(&now, &shown, sizeof(now)) != 0;
    if (!*fresh)
        return TRUE;
    ResolveFonts();
    shown = now;
    *p = (CtrOverlayPicture){.pixels = sOverlayPic, .w = CO_W, .h = H, .anchor = 1, .margin = CO_X};
    OverlayPicture(DrawContestSide, &shown, sOverlayPic, CO_W, H);
    return TRUE;
}

/* ------------------------------------------------------------------------ */
/* The move choice                                                          */
/* ------------------------------------------------------------------------ */

static void DrawContestWindow(const ViewState *s)
{
    const struct CtrContestView *v = &s->co;
    u8 label[40], *end;
    int oy = Plate(AREA_X, HEAD_Y - VIEW_OY, AREA_W, 36, sEmerald, PLATE_STATE_NORMAL), lines;

    MonIconAt(GetIconSpecies(v->species, v->personality), FALSE, 0, AREA_X + 24, oy + 16);
    TextIn(v->nick, AREA_X + 44, oy + 3, 150, 14, &sNormal, 'l', STYLE_WHITE, 0);
    TextIn(ContestWhichMove(), AREA_X + 44, oy + 17, 150, 12, &sSmall, 'l', STYLE_SOFT, 0);
    end = StringCopy(label, Ascii(CTR_TEXT("APPEAL ", "EXHIB. ", "NUMÉRO ", "ESIBIZ. ", "APELO ", "AUFTRITT ", "アピール ")));
    end = ConvertIntToDecimalStringN(end, v->round, STR_CONV_MODE_LEFT_ALIGN, 1);
    *end++ = CHAR_SLASH;
    ConvertIntToDecimalStringN(end, v->rounds, STR_CONV_MODE_LEFT_ALIGN, 1);
    TextIn(label, AREA_X + 194, oy, AREA_W - 194, 33, &sNormal, 'r', STYLE_WHITE, 10);
    /* The ringed one last, over its neighbours. */
    for (int k = 0; k < v->count; ++k)
        DrawContestMove(s, v, (v->selected + 1 + k) % v->count);
    oy = PlateEx(AREA_X, 150 - VIEW_OY, AREA_W, 52, sCreamPlate, PLATE_STATE_NORMAL, 0, 25, 4, 0);
    lines = TextLines(v->effect, 0, 0, AREA_W - 20, 14, 3, &sNormal, STYLE_INK, FALSE);
    TextLines(v->effect, AREA_X + 10, oy + 2 + (46 - lines * 14) / 2, AREA_W - 20, 14, 3, &sNormal, STYLE_INK, TRUE);
}

static void ContestHints(Hints *h)
{
    AddHint(h, "A", CTR_TEXT("USE", "USAR", "UTILISER", "USA", "USAR", "EINSETZEN", "つかう"));
    AddHint(h, "B", HINT_BACK);
}

/* ------------------------------------------------------------------------ */
/* The bottom screen's other pads in the window                             */
/* ------------------------------------------------------------------------ */

/* The Berry Blender fills it, but for the foot. */
static void DrawBlenderWindow(const ViewState *s)
{
    const u16 *back = sCache[CACHE_WINDOW];

    DrawBlender(s);
    for (int x = 0; back && x < W; ++x)
        memcpy(sDst + x * H, back + x * H, (H - (MW_FOOT_Y - 1)) * sizeof(*sDst));
}

/* Easy Chat's messages and questions, over the page. */
static void DrawEcSays(const ViewState *s)
{
    const struct CtrEasyChatView *v = &s->ec;
    Rgb green = {88, 192, 128};
    int lines = (v->says[0] != NULL) + (v->says[1] != NULL), h = 30 + lines * 15 + (v->asks ? 32 : 0), y = 114 - h / 2;
    int oy = Plate(26, y, 248, h, sCreamPlate, PLATE_STATE_NORMAL), line = oy + 12;

    for (int i = 0; i < 2; ++i)
        if (v->says[i])
        {
            TextIn(v->says[i], 26, line, 248, 15, &sNormal, 'c', STYLE_INK, 8);
            line += 15;
        }
    for (int k = 0; v->asks && k < 2; ++k)
    {
        int i = k ? s->winFocus & 1 : !(s->winFocus & 1), x = 44 + i * 108;
        int by = Plate(x, line + 6, 104, 24, i ? sCreamPlate : green, k ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);

        TextIn(i ? gText_No2 : gText_Yes2, x, by, 104, 24, &sSmall, 'c', i ? STYLE_INK : STYLE_WHITE, 3);
    }
}

static void DrawEasyChatWindow(const ViewState *s)
{
    DrawEasyChat(s);
    if (s->ec.says[0] || s->ec.says[1])
        DrawEcSays(s);
}

static void EasyChatHints(const ViewState *s, Hints *h)
{
    const struct CtrEasyChatView *v = &s->ec;

    switch (v->state)
    {
    case CTR_EC_QUIZ:
        AddHint(h, "A", CTR_TEXT("ANSWER", "RESPONDER", "RÉPONDRE", "RISPONDI", "RESPONDER", "ANTWORTEN", "こたえる"));
        AddHint(h, "B", HINT_CANCEL);
        return;
    case CTR_EC_MAIN:
        AddHint(h, "A", v->mainRow == v->rows ? HINT_CHOOSE
                      : CTR_TEXT("CHANGE WORD", "CAMBIAR PALABRA", "CHANGER MOT", "CAMBIA PAROLA", "MUDAR PALAVRA", "WORT ÄNDERN", "ことばを かえる"));
        AddHint(h, "START", "OK");
        AddHint(h, "B", HINT_CANCEL);
        return;
    case CTR_EC_KEYBOARD:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "SELECT", v->alphabet ? CTR_TEXT("GROUPS", "GRUPOS", "GROUPES", "GRUPPI", "GRUPOS", "GRUPPEN", "グループ") : "A-Z");
        AddHint(h, "B", HINT_BACK);
        return;
    case CTR_EC_WORDS_PAGE:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "SELECT", CTR_TEXT("PREVIOUS", "ANTERIOR", "PRÉCÉDENT", "PRECEDENTE", "ANTERIOR", "ZURÜCK", "まえ"));
        AddHint(h, "START", CTR_TEXT("NEXT", "SIGUIENTE", "SUIVANT", "SUCCESSIVA", "PRÓXIMA", "WEITER", "つぎ"));
        AddHint(h, "B", HINT_BACK);
        return;
    case CTR_EC_MESSAGE:
        AddHint(h, "A", HINT_ON);
        return;
    }
    if (v->asks)
    {
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_NO);
    }
}

static void FactoryHints(const ViewState *s, Hints *h)
{
    const struct CtrFactoryView *v = &s->fac;

    if (!v->count || !v->loaded)
        return;
    if (v->phase == CTR_FAC_INFO)
    {
        AddHint(h, "A", HINT_ON);
        return;
    }
    AddHint(h, "A", HINT_CHOOSE);
    AddHint(h, "B", v->phase == CTR_FAC_YESNO ? HINT_NO : v->phase == CTR_FAC_MENU ? HINT_BACK : HINT_CANCEL);
}
