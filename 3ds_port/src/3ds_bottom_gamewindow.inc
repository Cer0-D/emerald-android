/* Part of 3ds_bottom_ui.c: what the game opens itself in the single screen's
 * menu window (included after 3ds_bottom_window.inc): its titles, the shop,
 * the trade menu, the Union Room's chat and what a trade says. */

/* ------------------------------------------------------------------------ */
/* The title: what the window is up for                                     */
/* ------------------------------------------------------------------------ */

static void WindowTitle(ViewState *s, const u8 *title)
{
    s->winTitled = TRUE;
    CopyText(s->winTitle, sizeof(s->winTitle), title);
}

static const u8 *PyramidBagTitle(void)
{
    return Ascii(CTR_TEXT("BATTLE BAG", "BOLSA BATALLA", "SAC DE COMBAT", "BORSA LOTTA", "BOLSA DE BATALHA", "KAMPFBEUTEL", "バトルバッグ"));
}

static const u8 *BagTitle(ViewState *s)
{
    if (CtrPyramidBag_IsOpen())
        return PyramidBagTitle();
    switch (gBagPosition.location)
    {
    case ITEMMENULOCATION_SHOP:
        s->winMoney = GetMoney(&gSaveBlock1Ptr->money) + 1;
        return Ascii(CTR_TEXT("SELL ITEMS", "VENDER OBJETOS", "VENDRE", "VENDI STRUMENTI", "VENDER ITENS", "ITEMS VERKAUFEN", "どうぐを うる"));
    case ITEMMENULOCATION_ITEMPC:
        return Ascii(CTR_TEXT("DEPOSIT ITEM", "DEJAR OBJETO", "STOCKER OBJET", "DEPOSITA STRUMENTO", "GUARDAR ITEM", "ITEM ABLEGEN", "どうぐを あずける"));
    case ITEMMENULOCATION_BERRY_TREE:
        return Ascii(CTR_TEXT("PLANT A BERRY", "PLANTAR BAYA", "PLANTER UNE BAIE", "PIANTA UNA BACCA", "PLANTAR FRUTA", "BEERE PFLANZEN", "きのみを うえる"));
    case ITEMMENULOCATION_BERRY_BLENDER_CRUSH:
        return Ascii(CTR_TEXT("CHOOSE A BERRY", "ELEGIR BAYA", "CHOISIR UNE BAIE", "SCEGLI UNA BACCA", "ESCOLHER FRUTA", "BEERE WÄHLEN", "きのみを えらぶ"));
    case ITEMMENULOCATION_PCBOX:
    {
        static u8 text[WIN_TITLE];
        bool8 after = CTR_TEXT(FALSE, FALSE, FALSE, FALSE, FALSE, FALSE, TRUE);    /* Japanese: the name first */
        u8 *end = text;

        if (after)
            end = StringCopy(end, sGiveTo);
        end = StringCopy(end, Ascii(CTR_TEXT("GIVE TO ", "DAR A ", "DONNER À ", "DAI A ", "DAR A ", "FÜR ", "に もたせる")));
        if (!after)
            StringCopy(end, sGiveTo);
        return text;
    }
    }
    return Ascii(CTR_TEXT("CHOOSE AN ITEM", "ELEGIR OBJETO", "CHOISIR OBJET", "SCEGLI STRUMENTO", "ESCOLHER ITEM", "ITEM WÄHLEN", "どうぐを えらぶ"));
}

static const u8 *TradeTitle(void)
{
    return Ascii(CTR_TEXT("TRADE", "INTERCAMBIO", "ÉCHANGE", "SCAMBIO", "TROCA", "TAUSCH", "こうかん"));
}

static const u8 *PartyTitle(void)
{
    switch (gPartyMenu.menuType)
    {
    case PARTY_MENU_TYPE_CONTEST:
        return Ascii(CTR_TEXT("CONTEST ENTRY", "CONCURSO", "CONCOURS", "GARA", "CONCURSO", "WETTBEWERB", "コンテスト"));
    case PARTY_MENU_TYPE_DAYCARE:
        return Ascii(CTR_TEXT("POKéMON DAY CARE", "GUARDERÍA POKéMON", "PENSION POKéMON", "PENSIONE POKéMON", "CRECHE POKéMON", "POKéMON-PENSION", "そだてや"));
    case PARTY_MENU_TYPE_MOVE_RELEARNER:
        return Ascii(CTR_TEXT("MOVE RELEARNER", "RECORDAR MOVIMIENTO", "RAPPEL D'ATTAQUE", "RICORDA MOSSE", "RELEMBRAR GOLPE", "ATTACKEN-HELFER", "わざを おもいだす"));
    case PARTY_MENU_TYPE_UNION_ROOM_REGISTER:
    case PARTY_MENU_TYPE_UNION_ROOM_TRADE:
    case PARTY_MENU_TYPE_SPIN_TRADE:
        return TradeTitle();
    case PARTY_MENU_TYPE_CHOOSE_HALF:
        return Ascii(CTR_TEXT("BATTLE TEAM", "EQUIPO DE COMBATE", "ÉQUIPE DE COMBAT", "SQUADRA DI LOTTA", "EQUIPE DE BATALHA", "KAMPFTEAM", "さんか ポケモン"));
    case PARTY_MENU_TYPE_CHOOSE_MON:
        if (sTradeTalk)
            return TradeTitle();
        break;
    }
    if (gPartyMenu.action == PARTY_ACTION_GIVE_MAILBOX_MAIL)
        return Ascii(CTR_TEXT("GIVE MAIL", "DAR CARTA", "DONNER LETTRE", "DAI MESSAGGIO", "DAR CARTA", "BRIEF GEBEN", "メールを もたせる"));
    return SectionName(SCR_POKEMON);
}

static void SnapshotWindowTitle(ViewState *s)
{
    if (s->mode == MODE_BAG_MENU)
        WindowTitle(s, BagTitle(s));
    else if (s->mode == MODE_PARTY_MENU)
        WindowTitle(s, PartyTitle());
    else if (s->mode == MODE_SUMMARY)
        WindowTitle(s, SectionName(SCR_POKEMON));
}

/* Not over the trade menu: the two players' names are there (DrawGameTrade). */
static void DrawGameTitle(const ViewState *s)
{
    int oy = PlateEx(TITLE_X, HEAD_Y, TITLE_WIDE_W, HEAD_H, sLight, PLATE_STATE_NORMAL, TITLE_WIDE_W - 10, 30, PlateCut(HEAD_H), 0);
    TextIn(s->winTitle, TITLE_X, oy, TITLE_WIDE_W - 8, HEAD_H, &sNormal, 'l', STYLE_INK, 7);
    if (!s->winMoney)
    {
        DrawClock(s);
        return;
    }
    oy = Plate(CLOCK_X, HEAD_Y, CLOCK_W, HEAD_H, sLight, PLATE_STATE_NORMAL);
    TextIn(MoneyText(s->winMoney - 1), CLOCK_X, oy, CLOCK_W, HEAD_H, &sNormal, 'r', STYLE_INK, 8);
}

/* ------------------------------------------------------------------------ */
/* The state of MODE_WINDOW                                                 */
/* ------------------------------------------------------------------------ */

/* The Rental Pokemon's plates come up whole: once every icon on them is in. */
static void SnapshotFactory(ViewState *s)
{
    CtrFactory_GetView(&s->fac);
    s->fac.loaded = s->fac.count != 0;
    for (int i = 0; i < s->fac.count && i < CTR_FAC_MONS; ++i)
        if (!MonIconIn(GetIconSpecies(s->fac.species[i], s->fac.personality[i])))
            s->fac.loaded = FALSE;
}

/* A question and a message go where the bag's are drawn from. */
static void WindowSays(ViewState *s, bool8 asks, const u8 *text)
{
    if (asks)
    {
        CopyText(s->bv.text, sizeof(s->bv.text), text);
        s->winFocus = Menu_GetCursorPos();
    }
    else
        CopyText(s->bv.msg, sizeof(s->bv.msg), text);
}

static void SnapshotTradeMons(ViewState *s)
{
    u8 friend = (GetMultiplayerId() ^ 1) & 1;

    CopyText(s->trNames[0], sizeof(s->trNames[0]), gSaveBlock2Ptr->playerName);
    CopyText(s->trNames[1], sizeof(s->trNames[1]), gLinkPlayers[friend].name);
    for (int side = 0; side < 2; ++side)
    {
        struct Pokemon *party = side ? gEnemyParty : gPlayerParty;

        for (int i = 0; i < PARTY_SIZE; ++i)
        {
            ReadMonIcon(&s->trMons[side][i], &party[i]);
            if (s->trMons[side][i].species)
                ReadMon(&s->trMons[side][i], &party[i]);
        }
        if (s->tr.cards[side])
        {
            struct Pokemon *mon = &party[s->tr.cards[side] - 1];

            s->trShiny[side] = IsMonShiny(mon);
            for (int i = 0; i < MAX_MON_MOVES && !s->trMons[side][s->tr.cards[side] - 1].isEgg; ++i)
                s->trMoves[side][i] = GetMonData(mon, MON_DATA_MOVE1 + i);
        }
    }
}

static u16 TradePicSpecies(const ViewState *s, int side)
{
    const MonView *m = &s->trMons[side][s->tr.cards[side] - 1];

    return m->isEgg ? SPECIES_EGG : m->species == SPECIES_UNOWN ? m->iconSpecies : m->species;
}

static void SnapshotListWindow(ViewState *s);
static void SnapshotGroupWindow(ViewState *s);

static void SnapshotGameWindow(ViewState *s)
{
    s->winKind = GameWindowKind();
    switch (s->winKind)
    {
    case GAME_WIN_SHOP:
        if (!CtrShop_GetView(&s->sh))
        {
            s->native = NATIVE_BLANK;
            return;
        }
        s->native = NATIVE_SHOP;
        WindowTitle(s, s->sh.decor ? Ascii(CTR_TEXT("DECORATIONS", "DECORACIONES", "DÉCORATIONS", "DECORAZIONI", "DECORAÇÕES", "DEKORATIONEN", "もようがえグッズ"))
                                   : Ascii(CTR_TEXT("POKéMART", "TIENDA POKéMON", "BOUTIQUE POKéMON", "POKéMON MARKET", "POKéMART", "POKéMON-MARKT", "フレンドリィショップ")));
        s->winMoney = s->sh.money + 1;
        if (s->sh.state == CTR_SHOP_VIEW_YESNO || s->sh.state == CTR_SHOP_VIEW_MESSAGE)
            WindowSays(s, s->sh.state == CTR_SHOP_VIEW_YESNO, s->sh.text);
        return;
    case GAME_WIN_TRADE:
        /* On its way back from a summary: as it was left. */
        if (!CtrTrade_GetView(&s->tr))
        {
            if (sShown.native == NATIVE_TRADE)
                s->tr = sShown.tr;
            else
                s->tr.state = CTR_TRADE_VIEW_WAIT;
            if (s->tr.state == CTR_TRADE_VIEW_YESNO)
                s->tr.state = CTR_TRADE_VIEW_WAIT;
        }
        s->native = NATIVE_TRADE;
        SnapshotTradeMons(s);
        if (s->tr.state == CTR_TRADE_VIEW_YESNO || s->tr.state == CTR_TRADE_VIEW_WAIT)
            WindowSays(s, s->tr.state == CTR_TRADE_VIEW_YESNO, s->tr.text);
        return;
    case GAME_WIN_TRADE_SCENE:
        WindowTitle(s, TradeTitle());
        return;
    case GAME_WIN_MAIL:
        WindowTitle(s, GetItemName(CtrMail_Item()));
        return;
    case GAME_WIN_STORAGE:
        WindowTitle(s, Ascii(CTR_TEXT("POKéMON STORAGE", "SISTEMA DE CAJAS", "STOCKAGE POKéMON", "BOX POKéMON", "CAIXAS POKéMON", "POKéMON-LAGER", "ポケモンあずかりシステム")));
        s->boxKeys = CtrStorage_Keys();
        CtrFieldMenu_GetView(&s->fm);
        return;
    case GAME_WIN_PC_ITEMS:
    case GAME_WIN_RELEARNER:
    case GAME_WIN_POKEBLOCKS:
    case GAME_WIN_MAILBOX:
    case GAME_WIN_DECOR:
        SnapshotListWindow(s);
        return;
    case GAME_WIN_GROUP:
        SnapshotGroupWindow(s);
        return;
    case GAME_WIN_EASY_CHAT:
        s->native = CtrEasyChat_GetView(&s->ec) ? NATIVE_EASY_CHAT : NATIVE_BLANK;
        if (s->ec.asks)
            s->winFocus = Menu_GetCursorPos();
        return;
    case GAME_WIN_FACTORY:
        SnapshotFactory(s);
        s->native = s->fac.screen ? NATIVE_FACTORY : NATIVE_BLANK;
        return;
    case GAME_WIN_BLENDER:
        /* What it says before and after is the game's picture. */
        CtrBlender_GetView(&s->bl);
        if (s->bl.state && !CtrBlender_ShowsResults())
            s->native = NATIVE_BLENDER;
        else
            WindowTitle(s, Ascii(CTR_TEXT("BERRY BLENDER", "LICUADORA DE BAYAS", "MIXEUR À BAIES", "FRULLABACCHE", "LIQUIDIFICADOR", "BEERENMIXER", "きのみブレンダー")));
        BlenderAnimate(s);
        return;
    case GAME_WIN_CONTEST:
        CtrContest_GetView(&s->co);
        CtrContest_GetBoard(&s->cb);
        ContestAnimate(s);
        s->native = NATIVE_CONTEST;
        return;
    }
}

/* ------------------------------------------------------------------------ */
/* The shop's BUY                                                           */
/* ------------------------------------------------------------------------ */

#define SHOP_PIC_H 86

/* A decoration's own picture in the middle of its plate. */
static void DrawDecorPic(const u16 *picPal, const u8 *pic, int w, int h, int oy, int plateH)
{
    Pal pal;

    ToPals(&pal, picPal, 1);
    DrawSpriteDouble(pic, w, h, AREA_X + (BAG_LEFT_W - 16 * w) / 2, oy + (plateH - 4 - 16 * h) / 2, pal.c);
}

static void DrawShopPic(const struct CtrShopView *v)
{
    int h = v->decor ? BAG_LIST_H : SHOP_PIC_H, slot, below = GV_Y + SHOP_PIC_H + 3, bh = BAG_LIST_H - SHOP_PIC_H - 3;
    int oy = PlateEx(AREA_X, GV_Y, BAG_LEFT_W, h, sCreamPlate, PLATE_STATE_NORMAL, 0, 25, PlateCut(h), 0);
    u8 text[8] = {CHAR_MULT_SIGN};

    if (!v->decor || v->item == ITEM_NONE)
    {
        slot = ItemIcon(v->item != ITEM_NONE ? v->item : ITEM_LIST_END);
        if (slot >= 0)
            DrawSpriteDouble(sItemIcons[slot].tiles, 3, 3, AREA_X + (BAG_LEFT_W - 48) / 2, oy + (h - 52) / 2,
                             sItemIcons[slot].pal.c);
    }
    else if (v->picW)
        DrawDecorPic(v->picPal, v->pic, v->picW, v->picH, oy, h);
    if (v->decor)
        return;
    oy = Plate(AREA_X, below, BAG_LEFT_W, bh, sLight, PLATE_STATE_NORMAL);
    if (v->item == ITEM_NONE)
        return;
    TextIn(Ascii(CTR_TEXT("IN BAG", "EN BOLSA", "DANS SAC", "IN BORSA", "NA BOLSA", "IM BEUTEL", "もっている")), AREA_X, oy, 60, bh,
           &sSmall, 'l', STYLE_GRAY, 8);
    ConvertIntToDecimalStringN(text + 1, v->inBag, STR_CONV_MODE_LEFT_ALIGN, 3);
    TextIn(text, AREA_X + 54, oy, BAG_LEFT_W - 54, bh, &sNormal, 'r', STYLE_INK, 8);
}

static void DrawShopList(const struct CtrShopView *v)
{
    int x = BAG_LIST_X, w = BAG_LIST_W;

    FlatPlate(x, GV_Y, w, BAG_LIST_H);
    for (int k = 0; k < v->numRows; ++k)
    {
        /* The ringed one last, over its neighbours. */
        int i = (v->cursor + 1 + k) % v->numRows, ry = BAG_LIST_TOP + i * BAG_ROW_H, oy = ry;
        bool8 here = i == v->cursor;
        u8 style = here ? STYLE_WHITE : STYLE_INK;

        if (here)
            oy = PlateEx(x + 4, ry, w - 8, BAG_ROW_H, sEmerald,
                         v->state == CTR_SHOP_VIEW_LIST ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL, 0, 30, 3, 0);
        else if (i & 1)
            FillRect(x + 4, ry, w - 8, BAG_ROW_H, PackRgb(sOddRow.r, sOddRow.g, sOddRow.b));
        TextIn(v->names[i], x + 3, oy - 2, v->prices[i] ? w - 60 : w - 10, BAG_ROW_H, &sSmall, 'l', style, 6);
        if (v->prices[i])
            TextIn(MoneyText(v->prices[i]), x + w - 60, oy - 2, 54, BAG_ROW_H, &sSmall, 'r', style, 4);
    }
    Plate(BAG_BAR_X, GV_Y, 10, BAG_LIST_H, sGroupOff, PLATE_STATE_NORMAL);
    if (v->total > v->numRows && v->numRows > 0)
    {
        int th = max(18, BAG_LIST_H * v->numRows / v->total), rest = v->total - v->numRows;

        Plate(BAG_BAR_X, GV_Y + (BAG_LIST_H - th) * min(v->scroll, rest) / rest, 10, th, sEmerald, PLATE_STATE_NORMAL);
    }
}

static void DrawGameShop(const ViewState *s)
{
    const struct CtrShopView *v = &s->sh;
    u8 joined[sizeof(v->text)];
    const u8 *text;
    int oy, lines;

    DrawShopPic(v);
    DrawShopList(v);
    switch (v->state)
    {
    case CTR_SHOP_VIEW_COUNT: DrawCountPrice(v->text, v->count, v->max, v->price); return;
    case CTR_SHOP_VIEW_YESNO: DrawBagYesNo(s); return;
    case CTR_SHOP_VIEW_MESSAGE: DrawBagMessage(s); return;
    }
    oy = PlateEx(AREA_X, BAG_FOOT_Y, AREA_W, BAG_FOOT_H, sCreamPlate, PLATE_STATE_NORMAL, 0, 25, 4, 0);
    text = Rewrapped(joined, sizeof(joined), v->text);
    lines = TextLines(text, 0, 0, AREA_W - 20, 13, 3, &sNormal, STYLE_INK, FALSE);
    TextLines(text, AREA_X + 10, oy + 2 + (BAG_FOOT_H - 6 - lines * 13) / 2, AREA_W - 20, 13, 3, &sNormal, STYLE_INK, TRUE);
}

static void ShopHints(const ViewState *s, Hints *h)
{
    switch (s->sh.state)
    {
    case CTR_SHOP_VIEW_LIST:
        AddHint(h, "A", s->sh.item == ITEM_NONE ? HINT_CHOOSE
                      : CTR_TEXT("BUY", "COMPRAR", "ACHETER", "COMPRA", "COMPRAR", "KAUFEN", "かう"));
        AddHint(h, "B", CTR_TEXT("LEAVE", "SALIR", "QUITTER", "ESCI", "SAIR", "VERLASSEN", "やめる"));
        return;
    case CTR_SHOP_VIEW_COUNT:
        AddHint(h, "^v", "-/+1");
        AddHint(h, "<>", "-/+10");
        AddHint(h, "A", "OK");
        AddHint(h, "B", HINT_CANCEL);
        return;
    case CTR_SHOP_VIEW_YESNO:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_NO);
        return;
    case CTR_SHOP_VIEW_MESSAGE:
        if (s->sh.waiting)
            AddHint(h, "A", HINT_ON);
        return;
    }
}

/* ------------------------------------------------------------------------ */
/* The trade menu                                                           */
/* ------------------------------------------------------------------------ */

/* The player's blue, as in the party; the friend's violet. */
static const Rgb sFriend = {140, 112, 200};
#define TR_W 142
#define TR_X(side) (AREA_X + (side) * (TR_W + 4))
#define TR_BW 69
#define TR_BH 53

static void DrawTradeBox(const MonView *m, int side, int i, bool8 focus, bool8 chosen)
{
    int x = TR_X(side) + (i & 1) * (TR_BW + 4), y = GV_Y + (i / 2) * (TR_BH + 2), oy, x0, y0, x1, y1;
    const u8 *icon;

    if (!m->species)
    {
        Plate(x, y, TR_BW, TR_BH, sGroupOff, PLATE_STATE_NORMAL);
        return;
    }
    oy = Plate(x, y, TR_BW, TR_BH, chosen || focus ? sEmerald : side ? sFriend : sBlue,
               focus ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
    FillRect(x + 3, oy + 36, TR_BW - 6, 13, PackRgb(24, 56, 72));
    icon = MonIcon(m->iconSpecies, m->deoxys);
    if (icon)
    {
        SpriteBox(icon, 4, 4, &x0, &y0, &x1, &y1);
        DrawSprite(icon, 4, 4, Half(2 * (x + 20) - x0 - x1), Half(2 * (oy + 19) - y0 - y1),
                   sRes.monIconPal[gMonIconPaletteIndices[m->iconSpecies]].c);
    }
    if (m->held != HELD_NONE && sRes.holdTiles)
        DrawSprite(sRes.holdTiles + (m->held == HELD_MAIL ? 32 : 0), 1, 1, x + 24, oy + 26, sRes.holdPal.c);
    if (!m->isEgg)
    {
        StyledRight(&sSmall, LevelText(m->level), x + TR_BW - 5, oy + 5, STYLE_WHITE);
        GenderSign(x + TR_BW - 12, oy + 19, m->gender);
    }
    TextIn(m->nick, x, oy + 35, TR_BW, 14, &sSmall, 'c', STYLE_WHITE, 3);
}

static void DrawTradeCard(const ViewState *s, int side)
{
    const MonView *m = &s->trMons[side][s->tr.cards[side] - 1];
    int x = TR_X(side), h = BAG_LIST_H, slot;
    int oy = PlateEx(x, GV_Y, TR_W, h, sCreamPlate, PLATE_STATE_NORMAL, 0, 25, PlateCut(h), 0);

    slot = FrontPic(TradePicSpecies(s, side), s->trShiny[side]);
    if (slot >= 0)
        DrawSprite(sFronts[slot].tiles, 8, 8, x + 4, oy + 2, sFronts[slot].pal.c);
    StyledStr(FitFont(&sNormal, m->nick, 66), m->nick, x + 72, oy + 14, STYLE_INK);
    if (!m->isEgg)
    {
        StyledStr(&sNormal, LevelText(m->level), x + 72, oy + 32, STYLE_INK);
        GenderSign(x + 110, oy + 35, m->gender);
    }
    for (int i = 0; i < MAX_MON_MOVES; ++i)
    {
        u16 move = s->trMoves[side][i];
        int bx = x + 6 + (i & 1) * 66, by = oy + 70 + (i / 2) * 20;
        int o = Plate(bx, by, 64, 18, move ? sLight : sGroupOff, PLATE_STATE_NORMAL);

        if (move)
            TextIn(gMoveNames[move], bx, o, 64, 18, &sSmall, 'c', STYLE_INK, 2);
    }
}

/* The chosen one's menu, in place of the friend's party. */
static void DrawTradeMenu(const ViewState *s)
{
    const MonView *m = &s->trMons[0][s->tr.cursor % PARTY_SIZE];
    const u8 *entries[2] = {gText_Summary5, gText_Trade4};
    u8 text[64], *end = text;
    int oy = Plate(TR_X(1), GV_Y, TR_W, 53, sCreamPlate, PLATE_STATE_NORMAL);

    end = StringCopy(end, Ascii(CTR_TEXT("Do what with ", "¿Qué hacer con ", "Que faire de ", "Cosa fare con ", "O que fazer com ", "Was tun mit ", "")));
    end = StringCopy(end, m->nick);
    StringCopy(end, Ascii(CTR_TEXT("?", "?", " ?", "?", "?", "?", "を どうする？")));
    TextLines(text, TR_X(1) + 10, oy + 9, TR_W - 20, 15, 2, &sNormal, STYLE_INK, TRUE);
    for (int k = 0; k < 2; ++k)
    {
        int i = (s->tr.entryCursor + 1 + k) % 2;
        bool8 here = i == s->tr.entryCursor;

        oy = PlateEx(TR_X(1), GV_Y + 56 + i * 36, TR_W, 33, sSlate, here ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL, 36, 30,
                     PlateCut(33), 0);
        EntryDot(TR_X(1) + 16, oy + 16, here ? sEmerald : sSlate);
        TextIn(entries[i], TR_X(1) + 40, oy, TR_W - 40, 33, &sNormal, 'l', STYLE_WHITE, 6);
    }
}

static void DrawGameTrade(const ViewState *s)
{
    const struct CtrTradeView *v = &s->tr;
    bool8 says = v->text[0] != EOS && (v->state == CTR_TRADE_VIEW_YESNO || v->state == CTR_TRADE_VIEW_WAIT);
    bool8 list = v->state == CTR_TRADE_VIEW_LIST;

    for (int side = 0; side < 2; ++side)
    {
        int oy = Plate(TR_X(side), HEAD_Y - VIEW_OY, TR_W, HEAD_H, side ? sFriend : sBlue, PLATE_STATE_NORMAL);
        int n = says ? PARTY_SIZE - 2 : PARTY_SIZE;

        TextIn(s->trNames[side], TR_X(side), oy, TR_W, HEAD_H, &sNormal, 'c', STYLE_WHITE, 8);
        if (side && v->state == CTR_TRADE_VIEW_MENU)
            break;
        if (v->cards[side])
        {
            DrawTradeCard(s, side);
            continue;
        }
        /* What is said takes the last row's place. */
        for (int k = 0; k < n; ++k)
        {
            int at = v->cursor / PARTY_SIZE == side ? v->cursor % PARTY_SIZE : 0, i = (at + 1 + k) % PARTY_SIZE;
            bool8 here = v->cursor == side * PARTY_SIZE + i;

            if (says)
                i = k;
            DrawTradeBox(&s->trMons[side][i], side, i, list && here, v->state == CTR_TRADE_VIEW_MENU && here);
        }
    }
    if (v->state == CTR_TRADE_VIEW_MENU)
        DrawTradeMenu(s);
    else if (says && v->state == CTR_TRADE_VIEW_YESNO)
        DrawBagYesNo(s);
    else if (says)
        DrawBagMessage(s);
}

static void TradeHints(const ViewState *s, Hints *h)
{
    switch (s->tr.state)
    {
    case CTR_TRADE_VIEW_LIST:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "<>", CTR_TEXT("FRIEND'S SIDE", "LADO DEL AMIGO", "CÔTÉ DE L'AMI", "LATO DELL'AMICO", "LADO DO AMIGO", "SEITE DES FREUNDES", "あいての がわ"));
        AddHint(h, "B", CTR_TEXT("CANCEL TRADE", "CANCELAR", "ANNULER", "ANNULLA", "CANCELAR", "ABBRUCH", "やめる"));
        return;
    case CTR_TRADE_VIEW_MENU:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_BACK);
        return;
    case CTR_TRADE_VIEW_YESNO:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_NO);
        return;
    case CTR_TRADE_VIEW_WAIT:
        if (s->tr.waiting)
            AddHint(h, "A", HINT_ON);
        return;
    }
}

/* ------------------------------------------------------------------------ */
/* The Union Room's chat, on the naming window's keys                       */
/* ------------------------------------------------------------------------ */

#define CK 17
#define CK_STEP 20
#define CK_Y 104
#define CK_LOG_H 50
#define CK_ENTRY_Y 63
#define CK_TABS_Y 85
#define CK_NAME_W 54

/* "MAY", the game's own column, ":HELLO!": the name in its colour and what it
 * says apart; somebody coming or going, a line of its own. */
static void DrawChatSaid(const u8 *line, int y, u8 colour)
{
    u8 name[CTR_CHAT_LINE_LEN];
    int n = 0;

    while (line[n] != EOS && n < CTR_CHAT_LINE_LEN - 1
           && !(line[n] == EXT_CTRL_CODE_BEGIN && line[n + 1] == EXT_CTRL_CODE_CLEAR_TO))
    {
        name[n] = line[n];
        ++n;
    }
    name[n] = EOS;
    if (line[n] != EXT_CTRL_CODE_BEGIN)
    {
        StyledStr(FitFont(&sSmall, line, AREA_W - 16), line, AREA_X + 8, y, ChatLineStyle(colour));
        return;
    }
    line += n + 3;
    if (*line == CHAR_COLON)
        ++line;
    StyledStr(FitFont(&sSmall, name, CK_NAME_W - 4), name, AREA_X + 8, y, ChatLineStyle(colour));
    StyledStr(FitFont(&sSmall, line, AREA_W - 16 - CK_NAME_W), line, AREA_X + 8 + CK_NAME_W, y, STYLE_INK);
}

static void DrawChatWindowText(const struct CtrChatView *v)
{
    int oy = PlateEx(AREA_X, HEAD_Y, AREA_W, CK_LOG_H, sCreamPlate, PLATE_STATE_NORMAL, 0, 25, 4, 0), end;
    char left[8];

    if (v->state == CTR_CHAT_VIEW_PICK)
        TextLines(v->prompt, AREA_X + 12, oy + 8, AREA_W - 24, 15, 2, &sNormal, STYLE_INK, TRUE);
    else
        for (int i = 0; i < v->numLines; ++i)
            DrawChatSaid(v->lines[i], oy + 1 + i * 11, v->lineColor[i]);
    /* The message being written, and how much of it there is. */
    oy = Plate(AREA_X, CK_ENTRY_Y, AREA_W, 20, sCreamPlate, PLATE_STATE_NORMAL);
    end = TextIn(v->text, AREA_X, oy, AREA_W - 50, 20, &sNormal, 'l', STYLE_INK, 8);
    if (v->length < CTR_CHAT_MAX)
        FillRect(end + 1, oy + 14, 8, 2, PackRgb(255, 120, 40));
    FillRect(AREA_X + AREA_W - 44, oy + 4, 38, 11, PackRgb(16, 56, 44));
    snprintf(left, sizeof(left), "%u/%u", v->length, CTR_CHAT_MAX);
    TextIn(Ascii(left), AREA_X + AREA_W - 44, oy + 3, 38, 12, &sSmall, 'c', STYLE_WHITE, 0);
}

static void DrawChatWindowTabs(const struct CtrChatView *v)
{
    int x = AREA_X, w = AREA_W;

    TabKeys(CK_TABS_Y, 16, &x, &w);
    for (int i = 0; i < 4; ++i)
    {
        int tx = x + i * (w + 3) / 4, tw = x + (i + 1) * (w + 3) / 4 - 3 - tx;
        int oy = Plate(tx, CK_TABS_Y, tw, 16, i == v->page ? sEmerald : sCreamPlate, PLATE_STATE_NORMAL);

        TextIn(v->tabs[i], tx, oy, tw, 16, &sSmall, 'c', i == v->page ? STYLE_WHITE : STYLE_INK, 2);
    }
}

static void DrawChatWindowAsk(const ViewState *s)
{
    int oy = Plate(AREA_X, CK_Y, AREA_W, 98, sCreamPlate, PLATE_STATE_NORMAL);

    TextLines(s->ch.prompt, AREA_X + 14, oy + 10, AREA_W - 28, 14, 3, &sNormal, STYLE_INK, TRUE);
    if (s->ch.state != CTR_CHAT_VIEW_YESNO)
        return;
    for (int k = 0; k < 2; ++k)
    {
        int i = (s->winFocus ? 0 : 1) ^ k, x = AREA_X + AREA_W / 2 - 94 + i * 96;

        oy = Plate(x, CK_Y + 54, 92, 34, i ? sCancelGrey : sSlate,
                   i == (s->winFocus != 0) ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
        TextIn(i ? gText_No : gText_Yes, x, oy, 92, 34, &sNormal, 'c', STYLE_WHITE, 4);
    }
}

/* Two of the game's rows side by side: ten keys across, or two texts. */
static void DrawChatWindowKeys(const struct CtrChatView *v)
{
    bool8 live = v->state == CTR_CHAT_VIEW_KEYS || v->state == CTR_CHAT_VIEW_PICK;
    bool8 texts = v->page == CTR_CHAT_PAGE_REGISTER;
    int count = texts ? CTR_CHAT_ROWS : CTR_CHAT_ROWS * CTR_CHAT_COLS, x, w, oy;
    int at = texts ? v->row : v->row * CTR_CHAT_COLS + v->col;

    for (int k = 0; k < count; ++k)
    {
        int i = (at + 1 + k) % count, row = texts ? i : i / CTR_CHAT_COLS, col = texts ? 0 : i % CTR_CHAT_COLS;
        int y = CK_Y + row / 2 * CK_STEP;
        u8 state = live && i == at ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL;

        if (texts)
        {
            x = AREA_X + (row & 1) * 101;
            oy = Plate(x, y, 98, CK, sCreamPlate, state);
            TextIn(v->registered[row], x, oy, 98, CK, &sSmall, 'l', STYLE_INK, 7);
            continue;
        }
        x = AREA_X + ((row & 1) * CTR_CHAT_COLS + col) * CK_STEP;
        oy = Plate(x, y, CK, CK, v->keys[row][col][0] == EOS ? sGroupOff : sCreamPlate, state);
        TextIn(v->keys[row][col], x, oy, CK, CK, &sNormal, 'c', STYLE_INK, 0);
    }
    x = AREA_X + 10 * CK_STEP + 3;
    w = AREA_X + AREA_W - x;
    oy = Plate(x, CK_Y, w, 47, sRedPlate, PLATE_STATE_NORMAL);
    TextIn(Ascii(CTR_TEXT("DEL", "BORRAR", "EFFACER", "CANC.", "APAGAR", "LÖSCHEN", "けす")), x, oy, w, 47, &sNormal, 'c',
           STYLE_WHITE, 2);
    oy = Plate(x, CK_Y + 50, w, 47, sEmerald, PLATE_STATE_NORMAL);
    TextIn(ChatSendLabel(), x, oy, w, 47, &sNormal, 'c', STYLE_WHITE, 2);
}

static bool8 ChatAsks(const struct CtrChatView *v)
{
    return v->state == CTR_CHAT_VIEW_YESNO || v->state == CTR_CHAT_VIEW_MESSAGE;
}

static void DrawChatWindow(const ViewState *s)
{
    if (s->ch.state == CTR_CHAT_VIEW_NONE)
        return;                         /* the window is not up yet (WindowFrame) */
    DrawChatWindowText(&s->ch);
    DrawChatWindowTabs(&s->ch);
    if (ChatAsks(&s->ch))
        DrawChatWindowAsk(s);
    else
        DrawChatWindowKeys(&s->ch);
}

static void ChatHints(const ViewState *s, Hints *h)
{
    bool8 texts = s->ch.page == CTR_CHAT_PAGE_REGISTER;

    switch (s->ch.state)
    {
    case CTR_CHAT_VIEW_MESSAGE:
        return;                         /* it goes by itself */
    case CTR_CHAT_VIEW_YESNO:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_NO);
        return;
    case CTR_CHAT_VIEW_PICK:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_CANCEL);
        return;
    }
    AddHint(h, "A", HINT_CHOOSE);
    AddHint(h, "B", texts ? CTR_TEXT("DEL", "BORRAR", "EFF.", "CANC.", "APAGAR", "LÖSCH.", "けす")
                          : CTR_TEXT("DELETE", "BORRAR", "EFFACER", "CANCELLA", "APAGAR", "LÖSCHEN", "けす"));
    AddHint(h, "L/R", HINT_TAB);
    AddHint(h, "SELECT", texts ? CTR_TEXT("REGISTER", "GUARDAR", "ENREGISTRER", "REGISTRA", "REGISTRAR", "SPEICHERN", "とうろく") : "A/a");
    AddHint(h, "START", CTR_TEXT("SEND", "ENVIAR", "ENVOYER", "INVIA", "ENVIAR", "SENDEN", "そうしん"));
}

/* ------------------------------------------------------------------------ */
/* What a trade's scene says, over the game's picture                       */
/* ------------------------------------------------------------------------ */

#define CAP_W 232
#define CAP_H 38

static bool8 DrawSceneCaption(const void *text)
{
    int oy = Plate(0, 0, CAP_W, CAP_H, sCreamPlate, PLATE_STATE_NORMAL);
    int lines = TextLines(text, 0, 0, CAP_W - 20, 14, 2, &sNormal, STYLE_INK, FALSE);

    TextLines(text, 10, oy + (lines > 1 ? 3 : 10), CAP_W - 20, 14, 2, &sNormal, STYLE_INK, TRUE);
    return TRUE;
}

/* Every frame, once the state is read. */
static void SceneCaptionFrame(void)
{
    static u32 pic[CAP_W * CAP_H];
    static u8 shown[CTR_VIEW_TEXT];
    static bool8 up;
    u8 text[CTR_VIEW_TEXT];

    if (!sMw || sState.mode != MODE_WINDOW || sState.winKind != GAME_WIN_TRADE_SCENE
     || !CtrTrade_SceneText(text, sizeof(text)))
    {
        if (up)
            CtrVideo_WindowCaption(NULL, 0, 0, 0, 0);
        up = FALSE;
        return;
    }
    if (up && StringCompare(text, shown) == 0)
        return;
    ResolveFonts();
    StringCopy(shown, text);
    OverlayPicture(DrawSceneCaption, shown, pic, CAP_W, CAP_H);
    CtrVideo_WindowCaption(pic, 4, 118, CAP_W, CAP_H);
    up = TRUE;
}
