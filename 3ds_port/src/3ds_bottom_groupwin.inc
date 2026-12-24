/* Part of 3ds_bottom_ui.c: the wireless lists in the single screen's menu
 * window (included after 3ds_bottom_listwin.inc): the groups to join, the
 * members a leader waits for, and the Union Room's TRADING BOARD. The
 * player's own row is on a plate of its own, the others' under it. */

#define NW_YOU_H 24
#define NW_W (AREA_W - 12)
#define BX_WANT 84      /* the board's columns */
#define BX_OFFER 142

static const u8 *GroupId(u16 id)
{
    static u8 text[12];

    ConvertIntToDecimalStringN(StringCopy(text, Ascii(CTR_TEXT("ID ", "ID ", "ID ", "ID ", "ID ", "ID ", "ID "))), id,
                               STR_CONV_MODE_LEADING_ZEROS, 5);
    return text;
}

static void DrawGroupBar(int y, int h, const struct CtrGroupView *v)
{
    int x = AREA_X + AREA_W - 10, rest = v->total - v->numRows, th = v->total ? max(18, h * v->numRows / v->total) : h;

    Plate(x, y, 10, h, sGroupOff, PLATE_STATE_NORMAL);
    if (rest > 0)
        Plate(x, y + (h - th) * min(v->scroll, rest) / rest, 10, th, sEmerald, PLATE_STATE_NORMAL);
}

/* A row's ground, the cursor's on a plate; where its text goes. */
static int GroupRow(const struct CtrGroupView *v, int i, int y, int h)
{
    if (i == v->cursor)
        return PlateEx(AREA_X + 4, y, NW_W - 8, h, sEmerald, v->state == CTR_GROUP_VIEW_LIST ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL,
                       0, 30, 3, 0);
    if (i & 1)
        FillRect(AREA_X + 4, y, NW_W - 8, h, PackRgb(sOddRow.r, sOddRow.g, sOddRow.b));
    return y;
}

static void DrawGroupOffer(const struct CtrGroupRow *row, int x, int y, int h, u8 style)
{
    TextIn(row->name, x, y, 80, h, &sSmall, 'l', style, 6);
    if (row->species == SPECIES_NONE)
        return;
    if (row->species == SPECIES_EGG)
    {
        TextIn(gSpeciesNames[SPECIES_EGG], x + BX_OFFER, y, 80, h, &sSmall, 'l', style, 0);
        return;
    }
    DrawTypeIcon(row->type, x + BX_WANT, y + (h - 15) / 2);
    TextIn(gSpeciesNames[row->species], x + BX_OFFER, y, 80, h, &sSmall, 'l', style, 0);
    TextIn(MoveFigure(row->level), x, y, NW_W - 8, h, &sSmall, 'r', style, 6);
}

static void DrawTradeBoard(const struct CtrGroupView *v)
{
    int top = GV_Y + 16, y = top + NW_YOU_H + 3, h = GV_BOTTOM - y, rowH = (h - 6) / CTR_GROUP_ROWS, x = AREA_X + 4, oy;

    TextIn(Ascii(CTR_TEXT("NAME", "NOMBRE", "NOM", "NOME", "NOME", "NAME", "なまえ")), x, GV_Y, 80, 14, &sSmall, 'l', STYLE_INK, 6);
    TextIn(Ascii(CTR_TEXT("WANTED", "BUSCA", "VOULU", "CERCA", "BUSCA", "GESUCHT", "ほしい")), x + BX_WANT, GV_Y, 58, 14, &sSmall, 'l', STYLE_INK, 0);
    TextIn(Ascii(CTR_TEXT("OFFER", "OFRECE", "OFFRE", "OFFRE", "OFERTA", "ANGEBOT", "だす")), x + BX_OFFER, GV_Y, 60, 14, &sSmall, 'l', STYLE_INK, 0);
    TextIn(Ascii(CTR_TEXT("LV.", "NV.", "N.", "L.", "NV.", "LV.", "レベル")), x, GV_Y, NW_W - 8, 14, &sSmall, 'r', STYLE_INK, 6);
    oy = Plate(AREA_X, top, NW_W, NW_YOU_H, sBlue, PLATE_STATE_NORMAL);
    DrawGroupOffer(&v->own, x, oy + 1, NW_YOU_H - 3, STYLE_WHITE);
    FlatPlate(AREA_X, y, NW_W, h);
    for (int k = 0; k < v->numRows; ++k)
    {
        /* The ringed one last, over its neighbours. */
        int i = (v->cursor + 1 + k) % v->numRows;
        u8 style = i == v->cursor ? STYLE_WHITE : STYLE_INK;

        oy = GroupRow(v, i, y + 3 + i * rowH, rowH);
        if (v->scroll + i == v->total - 1)
            TextIn(Ascii(CTR_TEXT("EXIT", "SALIR", "QUITTER", "ESCI", "SAIR", "ENDE", "やめる")), x, oy, 80, rowH - 1, &sSmall, 'l', style, 6);
        else if (v->rows[i].name[0] != EOS)
            DrawGroupOffer(&v->rows[i], x, oy, rowH - 1, style);
    }
    DrawGroupBar(top, GV_BOTTOM - top, v);
}

static void DrawGroup(const ViewState *s)
{
    const struct CtrGroupView *v = &s->gr;
    int y = GV_Y + NW_YOU_H + 3, h = CTR_GROUP_ROWS * BAG_ROW_H + 6, foot = y + h + 3, footH = GV_BOTTOM - foot, oy, w = AREA_W, lines;
    bool8 join = v->kind == CTR_GROUP_JOIN;
    u8 joined[sizeof(v->text)];
    const u8 *text;

    if (v->kind == CTR_GROUP_BOARD)
    {
        DrawTradeBoard(v);
        return;
    }
    oy = Plate(AREA_X, GV_Y, AREA_W, NW_YOU_H, sBlue, PLATE_STATE_NORMAL);
    TextIn(v->own.name, AREA_X, oy, 120, NW_YOU_H, &sNormal, 'l', STYLE_WHITE, 10);
    TextIn(GroupId(v->own.id), AREA_X, oy, AREA_W, NW_YOU_H, &sNormal, 'r', STYLE_WHITE, 10);
    FlatPlate(AREA_X, y, NW_W, h);
    for (int k = 0; k < v->numRows; ++k)
    {
        int i = join ? (v->cursor + 1 + k) % v->numRows : k;
        const struct CtrGroupRow *row = &v->rows[i];
        bool8 here = join && i == v->cursor;
        u8 no[4], style = here ? STYLE_WHITE : row->busy ? STYLE_GRAY : STYLE_INK;

        oy = GroupRow(v, i, y + 3 + i * BAG_ROW_H, BAG_ROW_H) - 2;
        /* The leader is the group's first. */
        ConvertIntToDecimalStringN(no, v->scroll + i + (join ? 1 : 2), STR_CONV_MODE_LEADING_ZEROS, 2);
        TextIn(no, AREA_X + 3, oy, 30, BAG_ROW_H, &sSmall, 'l', here ? STYLE_WHITE : STYLE_GRAY, 6);
        if (row->name[0] == EOS)
            continue;
        TextIn(row->name, AREA_X + 32, oy, 120, BAG_ROW_H, &sSmall, 'l', style, 0);
        TextIn(GroupId(row->id), AREA_X, oy, NW_W - 6, BAG_ROW_H, &sSmall, 'r', style, 6);
    }
    DrawGroupBar(y, h, v);
    /* What the game says of it; asked, YES and NO beside it. */
    if (v->state == CTR_GROUP_VIEW_YESNO)
        w -= 2 * 62 + 4;
    oy = PlateEx(AREA_X, foot, w, footH, sCreamPlate, PLATE_STATE_NORMAL, 0, 25, 4, 0);
    text = Rewrapped(joined, sizeof(joined), v->text);
    lines = min(TextLines(text, 0, 0, w - 20, 13, 4, &sNormal, STYLE_INK, FALSE), 4);
    TextLines(text, AREA_X + 10, oy + 2 + (footH - 6 - lines * 13) / 2, w - 20, 13, 4, &sNormal, STYLE_INK, TRUE);
    for (int i = 0; i < 2 && v->state == CTR_GROUP_VIEW_YESNO; ++i)
    {
        int x = AREA_X + w + 2 + i * 64;

        oy = Plate(x, foot, 62, footH, i ? sCancelGrey : sSlate, i == s->winFocus ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
        TextIn(i ? gText_No : gText_Yes, x, oy, 62, footH, &sNormal, 'c', STYLE_WHITE, 3);
    }
}

static void SnapshotGroupWindow(ViewState *s)
{
    if (!CtrGroup_GetView(&s->gr))
    {
        s->native = NATIVE_BLANK;
        return;
    }
    s->native = NATIVE_GROUP;
    if (s->gr.kind == CTR_GROUP_BOARD)
        WindowTitle(s, Ascii(CTR_TEXT("TRADING BOARD", "PANEL INTERCAMBIO", "TABLEAU D'ÉCHANGE", "BACHECA SCAMBI", "QUADRO DE TROCAS", "TAUSCHBRETT", "こうかんボード")));
    else
        WindowTitle(s, s->gr.title);
    if (s->gr.state == CTR_GROUP_VIEW_YESNO)
        s->winFocus = Menu_GetCursorPos();
}

static void GroupHints(const ViewState *s, Hints *h)
{
    const struct CtrGroupView *v = &s->gr;

    switch (v->state)
    {
    case CTR_GROUP_VIEW_LIST:
        if (v->kind == CTR_GROUP_BOARD)
        {
            AddHint(h, "A", HINT_CHOOSE);
            AddHint(h, "B", HINT_BACK);
            return;
        }
        if (v->kind == CTR_GROUP_JOIN)
            AddHint(h, "A", CTR_TEXT("JOIN", "UNIRSE", "REJOINDRE", "UNISCITI", "ENTRAR", "BEITRETEN", "さんか"));
        else if (v->canStart)
            AddHint(h, "START", CTR_TEXT("BEGIN", "EMPEZAR", "COMMENCER", "INIZIA", "COMEÇAR", "BEGINNEN", "はじめる"));
        AddHint(h, "B", HINT_CANCEL);
        return;
    case CTR_GROUP_VIEW_YESNO:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_NO);
        return;
    case CTR_GROUP_VIEW_MESSAGE:
        AddHint(h, "A", HINT_ON);
        return;
    }
}
