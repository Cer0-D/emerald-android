/* Part of 3ds_bottom_ui.c: the game's own lists in the single screen's menu
 * window (included after 3ds_bottom_gamewindow.inc): the PC's items, the Move
 * Relearner's moves, the Pokéblock Case, the PC's MAILBOX and the decorations,
 * laid out as the bag is. */

/* ------------------------------------------------------------------------ */
/* What they share                                                          */
/* ------------------------------------------------------------------------ */

static void DrawListRows(const struct CtrWindowListView *v)
{
    int x = BAG_LIST_X, w = BAG_LIST_W;
    bool8 swap = v->state == CTR_WL_SWAP;

    FlatPlate(x, GV_Y, w, BAG_LIST_H);
    for (int k = 0; k < v->numRows; ++k)
    {
        /* The ringed one last, over its neighbours. */
        int i = (v->cursor + 1 + k) % v->numRows, ry = BAG_LIST_TOP + i * BAG_ROW_H, oy = ry;
        bool8 here = swap ? i == v->swapRow : i == v->cursor;
        const u8 *value = v->levels[i] ? LevelText(v->levels[i]) : v->values[i];
        u8 style = here ? STYLE_WHITE : STYLE_INK;

        if (here)
            oy = PlateEx(x + 4, ry, w - 8, BAG_ROW_H, sEmerald,
                         v->state == CTR_WL_LIST ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL, 0, 30, 3, 0);
        else if (i & 1)
            FillRect(x + 4, ry, w - 8, BAG_ROW_H, PackRgb(sOddRow.r, sOddRow.g, sOddRow.b));
        TextIn(v->names[i], x + 3, oy - 2, value[0] != EOS ? w - 50 : w - 10, BAG_ROW_H, &sSmall, 'l', style, 6);
        if (value[0] != EOS)
            TextIn(value, x + w - 60, oy - 2, 54, BAG_ROW_H, &sSmall, 'r', style, 4);
        /* Where the one being moved would go: a line over that row. */
        if (swap && i == v->cursor && !here)
            FillRect(x + 4, ry - 1, w - 8, 2, PackRgb(sEmerald.r, sEmerald.g, sEmerald.b));
    }
    Plate(BAG_BAR_X, GV_Y, 10, BAG_LIST_H, sGroupOff, PLATE_STATE_NORMAL);
    if (v->total > v->numRows && v->numRows > 0)
    {
        int th = max(18, BAG_LIST_H * v->numRows / v->total), rest = v->total - v->numRows;

        Plate(BAG_BAR_X, GV_Y + (BAG_LIST_H - th) * min(v->scroll, rest) / rest, 10, th, sEmerald, PLATE_STATE_NORMAL);
    }
}

static void DrawListIcon(u16 item)
{
    int slot = ItemIcon(item);
    int oy = PlateEx(AREA_X, GV_Y, BAG_LEFT_W, SHOP_PIC_H, sCreamPlate, PLATE_STATE_NORMAL, 0, 25, PlateCut(SHOP_PIC_H), 0);

    if (slot >= 0)
        DrawSpriteDouble(sItemIcons[slot].tiles, 3, 3, AREA_X + (BAG_LEFT_W - 48) / 2, oy + (SHOP_PIC_H - 52) / 2,
                         sItemIcons[slot].pal.c);
}

/* A figure and what it is, under the picture; `value` NULL on the row that leaves. */
static void DrawListFigure(const char *name, const u8 *value, int y, int h)
{
    int oy = Plate(AREA_X, y, BAG_LEFT_W, h, sLight, PLATE_STATE_NORMAL);

    if (!value)
        return;
    TextIn(Ascii(name), AREA_X, oy, 72, h, &sSmall, 'l', STYLE_GRAY, 8);
    TextIn(value, AREA_X + 54, oy, BAG_LEFT_W - 54, h, &sNormal, 'r', STYLE_INK, 8);
}

/* A message, a question, or what the row is. FALSE: the foot is the caller's. */
static bool8 DrawListFoot(const ViewState *s)
{
    const struct CtrWindowListView *v = &s->wl;
    u8 joined[sizeof(v->text)], count[8] = {CHAR_MULT_SIGN};
    const u8 *text;
    int oy, lines, x = AREA_X + AREA_W - 80;

    switch (v->state)
    {
    case CTR_WL_YESNO: DrawBagYesNo(s); return TRUE;
    case CTR_WL_MESSAGE: DrawBagMessage(s); return TRUE;
    case CTR_WL_COUNT:
        BagPrompt(v->text, AREA_W - 84);
        ConvertIntToDecimalStringN(count + 1, v->count, STR_CONV_MODE_LEADING_ZEROS, v->max >= 100 ? 3 : 2);
        oy = Plate(x, BAG_FOOT_Y, 80, BAG_FOOT_H, sLight, PLATE_STATE_FOCUS);
        TextIn(count, x, oy, 80, BAG_FOOT_H, &sNormal, 'c', STYLE_INK, 2);
        return TRUE;
    }
    if (v->text[0] == EOS)
        return FALSE;
    oy = PlateEx(AREA_X, BAG_FOOT_Y, AREA_W, BAG_FOOT_H, sCreamPlate, PLATE_STATE_NORMAL, 0, 25, 4, 0);
    text = Rewrapped(joined, sizeof(joined), v->text);
    lines = TextLines(text, 0, 0, AREA_W - 20, 13, 3, &sNormal, STYLE_INK, FALSE);
    TextLines(text, AREA_X + 10, oy + 2 + (BAG_FOOT_H - 6 - lines * 13) / 2, AREA_W - 20, 13, 3, &sNormal, STYLE_INK, TRUE);
    return TRUE;
}

/* ------------------------------------------------------------------------ */
/* The PC's items                                                           */
/* ------------------------------------------------------------------------ */

static void DrawPcItems(const ViewState *s)
{
    const struct CtrWindowListView *v = &s->wl;
    u8 have[8] = {CHAR_MULT_SIGN};

    DrawListIcon(v->item != ITEM_NONE ? v->item : ITEM_LIST_END);
    ConvertIntToDecimalStringN(have + 1, v->have, STR_CONV_MODE_LEFT_ALIGN, 3);
    DrawListFigure(CTR_TEXT("IN PC", "EN PC", "DANS PC", "NEL PC", "NO PC", "IM PC", "パソコン"), v->item != ITEM_NONE ? have : NULL,
                   GV_Y + SHOP_PIC_H + 3, BAG_LIST_H - SHOP_PIC_H - 3);
    DrawListRows(v);
    DrawListFoot(s);
}

/* ------------------------------------------------------------------------ */
/* The Move Relearner                                                       */
/* ------------------------------------------------------------------------ */

static const u8 *MoveFigure(int n)
{
    static u8 text[4][8];
    static u8 at;
    u8 *out = text[at = (at + 1) % ARRAY_COUNT(text)];

    if (n < 0)
        return Ascii("--");
    ConvertIntToDecimalStringN(out, n, STR_CONV_MODE_LEFT_ALIGN, 3);
    return out;
}

static void DrawRelearner(const ViewState *s)
{
    const struct CtrWindowListView *v = &s->wl;
    const MonView *m = &s->trMons[0][0];
    const struct BattleMove *move = &gBattleMoves[v->move];
    const struct ContestMove *contest = &gContestMoves[v->move];
    const struct ContestEffect *effect = &gContestEffects[contest->effect];
    bool8 any = v->move != MOVE_NONE;
    int oy = PlateEx(AREA_X, GV_Y, BAG_LEFT_W, 46, sCreamPlate, PLATE_STATE_NORMAL, 0, 25, PlateCut(46), 0);
    int last = GV_Y + 97;

    MonIconAt(m->iconSpecies, m->deoxys, 0, AREA_X + 22, oy + 21);
    StyledStr(FitFont(&sNormal, m->nick, BAG_LEFT_W - 46), m->nick, AREA_X + 42, oy + 6, STYLE_INK);
    if (any && v->contest)
    {
        u8 cat = contest->contestCategory % CONTEST_CATEGORIES_COUNT;

        if (sRes.typeTiles)
            DrawSprite(sRes.typeTiles + (NUMBER_OF_MON_TYPES + cat) * 8 * 32, 4, 2, AREA_X + 42, oy + 23,
                       sRes.typePal[sContestIconPal[cat]].c);
    }
    else if (any)
        DrawTypeIcon(move->type, AREA_X + 42, oy + 23);
    if (v->contest)
    {
        DrawListFigure(CTR_TEXT("APPEAL", "ATRACTIVO", "ATTRAIT", "RICHIAMO", "APELO", "REIZ", "アピール"),
                       any ? MoveFigure(effect->appeal == 0xFF ? 0 : effect->appeal / 10) : NULL, GV_Y + 49, 21);
        DrawListFigure(CTR_TEXT("JAM", "OBSTRUIR", "BROUILLAGE", "DISTURBO", "BLOQUEIO", "STÖRUNG", "ぼうがい"),
                       any ? MoveFigure(effect->jam == 0xFF ? 0 : effect->jam / 10) : NULL, GV_Y + 73, 21);
    }
    else
    {
        DrawListFigure(CTR_TEXT("POWER", "POTENCIA", "PUISS.", "POTENZA", "PODER", "STÄRKE", "いりょく"),
                       any ? MoveFigure(move->power < 2 ? -1 : move->power) : NULL, GV_Y + 49, 21);
        DrawListFigure(CTR_TEXT("ACCURACY", "PRECISIÓN", "PRÉCISION", "PRECISIONE", "PRECISÃO", "GENAUIGK.", "めいちゅう"),
                       any ? MoveFigure(move->accuracy ? move->accuracy : -1) : NULL, GV_Y + 73, 21);
    }
    DrawListFigure(CTR_TEXT("PP", "PP", "PP", "PP", "PP", "AP", "PP"), any ? MoveFigure(move->pp) : NULL, last,
                   GV_Y + BAG_LIST_H - last);
    DrawListRows(v);
    DrawListFoot(s);
}

/* ------------------------------------------------------------------------ */
/* The Pokéblock Case                                                       */
/* ------------------------------------------------------------------------ */

/* What to do with it, along the foot, as the bag's own (DrawBagActions). */
static void DrawPokeblockMenu(const struct CtrFieldMenuView *m)
{
    int n = max(m->count, 1), w = (AREA_W - (n - 1) * 2) / n;

    for (int k = 0; k < m->count; ++k)
    {
        int i = (m->cursor + 1 + k) % m->count, x = AREA_X + i * (w + 2);
        int oy = Plate(x, BAG_FOOT_Y, w, BAG_FOOT_H, i == m->count - 1 ? sCancelGrey : sSlate,
                       i == m->cursor ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);

        TextIn(m->text[i], x, oy, w, BAG_FOOT_H, &sNormal, 'c', STYLE_WHITE, 3);
    }
}

static void DrawPokeblocks(const ViewState *s)
{
    static const u8 *const flavours[] = {gText_Spicy, gText_Dry, gText_Sweet, gText_Bitter, gText_Sour};
    const struct CtrWindowListView *v = &s->wl;
    int oy;

    DrawListIcon(ITEM_POKEBLOCK_CASE);
    DrawListFigure(CTR_TEXT("FEEL", "TEXTURA", "GOÛT", "GUSTO", "TEXTURA", "WÜRZE", "なめらかさ"), v->at >= 0 ? MoveFigure(v->have) : NULL,
                   GV_Y + SHOP_PIC_H + 3, BAG_LIST_H - SHOP_PIC_H - 3);
    DrawListRows(v);
    if (v->state == CTR_WL_MENU && s->fm.count)
    {
        DrawPokeblockMenu(&s->fm);
        return;
    }
    if (DrawListFoot(s))
        return;
    oy = PlateEx(AREA_X, BAG_FOOT_Y, AREA_W, BAG_FOOT_H, sCreamPlate, PLATE_STATE_NORMAL, 0, 25, 4, 0);
    for (int i = 0; i < FLAVOR_COUNT && v->at >= 0; ++i)
    {
        int x = AREA_X + 4 + i * 56;
        u8 style = v->flavours[i] ? STYLE_INK : STYLE_GRAY;

        TextIn(flavours[i], x, oy + 5, 56, 14, &sSmall, 'c', style, 0);
        TextIn(MoveFigure(v->flavours[i]), x, oy + 19, 56, 16, &sNormal, 'c', style, 0);
    }
}

/* ------------------------------------------------------------------------ */
/* The PC's MAILBOX                                                         */
/* ------------------------------------------------------------------------ */

static void DrawMailbox(const ViewState *s)
{
    const struct CtrWindowListView *v = &s->wl;
    u8 full[8], *end;

    DrawListIcon(v->item != ITEM_NONE ? v->item : ITEM_LIST_END);
    end = ConvertIntToDecimalStringN(full, v->have, STR_CONV_MODE_LEFT_ALIGN, 2);
    *end++ = CHAR_SLASH;
    ConvertIntToDecimalStringN(end, v->max, STR_CONV_MODE_LEFT_ALIGN, 2);
    DrawListFigure(CTR_TEXT("IN PC", "EN PC", "DANS PC", "NEL PC", "NO PC", "IM PC", "パソコン"), full,
                   GV_Y + SHOP_PIC_H + 3, BAG_LIST_H - SHOP_PIC_H - 3);
    DrawListRows(v);
    if (v->state == CTR_WL_MENU && s->fm.count)
        DrawPokeblockMenu(&s->fm);
    else
        DrawListFoot(s);
}

/* ------------------------------------------------------------------------ */
/* The decorations                                                          */
/* ------------------------------------------------------------------------ */

static void DrawDecor(const ViewState *s)
{
    static const Rgb base = {232, 72, 64}, room = {72, 128, 232};   /* the game's two balls */
    const struct CtrWindowListView *v = &s->wl;
    u8 mark = v->at >= 0 ? v->marks[v->cursor] : 0;

    if (v->at < 0)
        DrawListIcon(ITEM_LIST_END);
    else
    {
        int oy = PlateEx(AREA_X, GV_Y, BAG_LEFT_W, SHOP_PIC_H, sCreamPlate, PLATE_STATE_NORMAL, 0, 25, PlateCut(SHOP_PIC_H), 0);

        if (v->picW)
            DrawDecorPic(v->picPal, v->pic, v->picW, v->picH, oy, SHOP_PIC_H);
    }
    DrawListFigure(CTR_TEXT("IN USE", "EN USO", "UTILISÉ", "IN USO", "EM USO", "BENUTZT", "しようちゅう"),
                   mark == CTR_WL_MARK_BASE ? Ascii(CTR_TEXT("BASE", "BASE", "BASE", "BASE", "BASE", "BASIS", "きち"))
                   : mark == CTR_WL_MARK_ROOM ? Ascii(CTR_TEXT("ROOM", "CUARTO", "CHAMBRE", "CAMERA", "QUARTO", "ZIMMER", "へや")) : NULL,
                   GV_Y + SHOP_PIC_H + 3, BAG_LIST_H - SHOP_PIC_H - 3);
    DrawListRows(v);
    for (int i = 0; i < v->numRows; ++i)
        if (v->marks[i])
            RingDot(BAG_LIST_X + BAG_LIST_W - 15, BAG_LIST_TOP + i * BAG_ROW_H + 6, 7, 14, v->marks[i] == CTR_WL_MARK_BASE ? base : room);
    DrawListFoot(s);
}

/* ------------------------------------------------------------------------ */
/* Their state and their buttons                                            */
/* ------------------------------------------------------------------------ */

static void SnapshotListWindow(ViewState *s)
{
    static const u8 natives[] = {NATIVE_PC_ITEMS, NATIVE_RELEARNER, NATIVE_POKEBLOCKS, NATIVE_MAILBOX, NATIVE_DECOR};
    static bool8 (*const views[])(struct CtrWindowListView *view) =
        {CtrPcItems_GetView, CtrRelearner_GetView, CtrPokeblocks_GetView, CtrMailbox_GetView, CtrDecor_GetView};
    int which = s->winKind - GAME_WIN_PC_ITEMS;

    if (!views[which](&s->wl))
    {
        s->native = NATIVE_BLANK;
        return;
    }
    s->native = natives[which];
    switch (which)
    {
    case 0: WindowTitle(s, s->wl.toss ? gText_TossItem : gText_WithdrawItem); break;
    case 1:
        WindowTitle(s, Ascii(CTR_TEXT("MOVE RELEARNER", "RECORDAR MOVIMIENTO", "RAPPEL D'ATTAQUE", "RICORDA MOSSE",
                                      "RELEMBRAR GOLPE", "ATTACKEN-HELFER", "わざを おもいだす")));
        ReadMonIcon(&s->trMons[0][0], &gPlayerParty[s->wl.mon % PARTY_SIZE]);
        ReadMon(&s->trMons[0][0], &gPlayerParty[s->wl.mon % PARTY_SIZE]);
        break;
    case 2:
        WindowTitle(s, GetItemName(ITEM_POKEBLOCK_CASE));
        if (s->wl.state == CTR_WL_MENU)
            CtrFieldMenu_GetView(&s->fm);
        break;
    case 3:
        WindowTitle(s, gText_Mailbox);
        if (s->wl.state == CTR_WL_MENU)
            CtrFieldMenu_GetView(&s->fm);
        break;
    case 4: WindowTitle(s, s->wl.title); break;
    }
    if (s->wl.state == CTR_WL_YESNO || s->wl.state == CTR_WL_MESSAGE)
        WindowSays(s, s->wl.state == CTR_WL_YESNO, s->wl.text);
}

static void ListHints(const ViewState *s, Hints *h)
{
    const struct CtrWindowListView *v = &s->wl;

    switch (v->state)
    {
    case CTR_WL_LIST:
        AddHint(h, "A", v->at < 0 ? HINT_CHOOSE
                      : s->native == NATIVE_RELEARNER ? CTR_TEXT("TEACH", "ENSEÑAR", "APPRENDRE", "INSEGNA", "ENSINAR", "LEHREN", "おしえる")
                      : s->native != NATIVE_PC_ITEMS ? HINT_CHOOSE
                      : v->toss ? CTR_TEXT("TOSS", "TIRAR", "JETER", "BUTTA", "JOGAR FORA", "WEGWERFEN", "すてる")
                                : CTR_TEXT("WITHDRAW", "SACAR", "RETIRER", "RITIRA", "RETIRAR", "AUFNEHMEN", "ひきだす"));
        if (s->native == NATIVE_RELEARNER)
        {
            AddHint(h, "<>", v->contest ? CTR_TEXT("BATTLE INFO", "DATOS DE COMBATE", "INFOS COMBAT", "DATI LOTTA", "DADOS DE BATALHA", "KAMPFDATEN", "たたかう わざ")
                                        : CTR_TEXT("CONTEST INFO", "DATOS DE CONCURSO", "INFOS CONCOURS", "DATI GARA", "DADOS DE CONCURSO", "WETTB.-DATEN", "コンテスト わざ"));
            AddHint(h, "B", HINT_CANCEL);
            return;
        }
        if (v->at >= 0 && s->native != NATIVE_MAILBOX && s->native != NATIVE_DECOR)
            AddHint(h, "SELECT", CTR_TEXT("MOVE", "MOVER", "DÉPLACER", "SPOSTA", "MOVER", "BEWEGEN", "いれかえる"));
        AddHint(h, "B", HINT_BACK);
        return;
    case CTR_WL_COUNT:
        AddHint(h, "^v", "-/+1");
        AddHint(h, "<>", "-/+10");
        AddHint(h, "A", "OK");
        AddHint(h, "B", HINT_CANCEL);
        return;
    case CTR_WL_SWAP:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_CANCEL);
        return;
    case CTR_WL_MENU:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_BACK);
        return;
    case CTR_WL_YESNO:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_NO);
        return;
    case CTR_WL_MESSAGE:
        if (v->waiting)
            AddHint(h, "A", HINT_ON);
        return;
    }
}
