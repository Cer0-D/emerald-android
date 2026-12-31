/* Part of 3ds_bottom_ui.c: the single screen's menu window, its backdrop,
 * header, hints and frame. */

/* ------------------------------------------------------------------------ */
/* The menu window                                                          */
/* ------------------------------------------------------------------------ */

/*
 * With NEW SINGLE-SCREEN MENUS on, an entry of the start menu
 * (3ds_bottom_startmenu.inc) opens in a window beside it, both over the
 * game's picture. What is in the window is the bottom screen's own section:
 * the same Draw functions, tables and state, laid out for the window's size
 * instead of the bottom screen's (sMw: AREA_*, LAY_EXTRA). Nothing of a
 * section is written twice, so an option, a tab or a row added to the bottom
 * screen is in the window as well.
 *
 *   canvas x 0..300, y 5..229     the window, its frame 2 wide
 *   y 11..35                      the title and the clock (HEAD_Y)
 *   y 38..202                     the section (AREA_*)
 *   y 207..227                    the foot: which button does what
 *
 * The window is not touched: it is on the top screen, which has no touch on a
 * 3DS. What a section has only to be tapped is not drawn in it (`if (!sMw)`)
 * and has a button instead, named in the foot (WindowHints) and read in
 * 3ds_bottom_windowkeys.inc.
 *
 * The canvas is the bottom screen's; the part above is all of it that shows.
 * android_video.c lays it over the game inside the frame made here.
 */

#define MW_X 0
#define MW_Y 5
#define MW_W 300
#define MW_H 224
#define MW_BORDER 2
#define MW_CUT 5
#define MW_MARGIN 8             /* room round it for its shadow */
#define MW_IN_W (MW_W - 2 * MW_BORDER)
#define MW_IN_H (MW_H - 2 * MW_BORDER)
#define MW_FOOT 20
#define MW_FOOT_Y (MW_Y + MW_H - MW_BORDER - MW_FOOT)
#define MW_PIC_W (MW_W + 2 * MW_MARGIN)
#define MW_PIC_H (MW_H + 2 * MW_MARGIN)
/* The game's window in it (the PokéNav, the classic menus). */
#define MW_GAME_X 30
#define MW_GAME_Y 40

#ifdef PLATFORM_ANDROID
int gCtrBottomW = CTR_BOTTOM_WIDTH_START, gCtrBottomH = CTR_BOTTOM_HEIGHT_START;
/* The game's picture on the bottom screen: in its middle. */
#define WIN_X_CENTRED ((W - 240) / 2)
int gCtrBottomWinX = 40, gCtrBottomWinScreenY = CTR_BOTTOM_WIN_Y + (CTR_BOTTOM_HEIGHT_START - 240) / 2;
#endif

/* The window's inside, romfs/bottom/window.bin (scripts/gen_menu_art.py
 * --window), on the canvas; without it, the dock's dark over the plain mint. */
static void BuildWindowCaches(void)
{
#ifdef PLATFORM_ANDROID
    FILE *f;
    u8 head[20];
    bool8 ok = FALSE;
    u16 *dst = sCache[CACHE_WINDOW];
    static u16 column[MW_IN_H];

    if (!dst)
        dst = sCache[CACHE_WINDOW] = malloc(CANVAS_BYTES_MAX);
    if (!sCache[CACHE_WINDOW_GAME])
        sCache[CACHE_WINDOW_GAME] = malloc(CANVAS_BYTES_MAX);
    if (!dst)
        return;
    memcpy(dst, sCache[CACHE_MENU], CANVAS_BYTES);
    f = fopen("romfs:/bottom/window.bin", "rb");
    if (f)
    {
        ok = fread(head, 1, sizeof(head), f) == sizeof(head) && memcmp(head, "EM3DMNU1", 8) == 0
          && (head[16] | (head[17] << 8)) == MW_IN_W && (head[18] | (head[19] << 8)) == MW_IN_H;
        for (int x = 0; ok && x < MW_IN_W; ++x)
        {
            ok = fread(column, sizeof(u16), MW_IN_H, f) == MW_IN_H;
            if (ok)
                memcpy(dst + (MW_X + MW_BORDER + x) * H + (H - (MW_Y + MW_BORDER) - MW_IN_H), column, sizeof(column));
        }
        fclose(f);
    }
    if (!ok)
    {
        CtrLog_Write(CTR_LOG_ERROR, "bottom: romfs/bottom/window.bin missing or bad, plain backdrop");
        sDst = dst;
        FillRect(MW_X + MW_BORDER, MW_Y + MW_BORDER, MW_IN_W, MW_IN_H, PackRgb(148, 214, 174));
        FillRect(MW_X + MW_BORDER, MW_FOOT_Y, MW_IN_W, MW_FOOT, PackRgb(18, 52, 40));
    }
    if (sCache[CACHE_WINDOW_GAME])
    {
        memcpy(sCache[CACHE_WINDOW_GAME], dst, CANVAS_BYTES);
        sDst = sCache[CACHE_WINDOW_GAME];
        DrawChamferFrame(MW_GAME_X - 2, MW_GAME_Y - 2, 240 + 4, 160 + 4, 4, 2);
        FillRect(MW_GAME_X, MW_GAME_Y, 240, 160, 0);
    }
    sDst = sCanvas;
#endif
}

/* The frame round the window and how much of the canvas each pixel shows,
 * for the compositor (CtrMenuWindowPicture). Made once. */
static const CtrMenuWindowPicture *WindowPicture(void)
{
    static u32 *frame;
    static u8 *inside;
    static CtrMenuWindowPicture pic;
    static const Rgbf ink = {22, 28, 38}, shadow = {8, 36, 24}, rimTop = {252, 245, 234}, rimLow = {236, 224, 208};

    if (frame)
        return &pic;
    frame = malloc(MW_PIC_W * MW_PIC_H * sizeof(*frame));
    inside = malloc(MW_PIC_W * MW_PIC_H);
    if (!frame || !inside)
    {
        free(frame);
        free(inside);
        frame = NULL;
        inside = NULL;
        return NULL;
    }
    for (int j = 0; j < MW_PIC_H; ++j)
        for (int i = 0; i < MW_PIC_W; ++i)
        {
            float u = i - MW_MARGIN + 0.5f, v = j - MW_MARGIN + 0.5f;
            float hole = Cover(ChamferDist(u, v, MW_BORDER, MW_BORDER, MW_IN_W, MW_IN_H, MW_CUT - 1));
            Px p = {1.0f, 0, 0, 0};
            u32 r, g, b, a;

            Paint(&p, shadow, 0.55f * Blurred(ChamferDist(u, v, 0, 3.5f, MW_W, MW_H, MW_CUT), 1.2f));
            Paint(&p, ink, Cover(ChamferDist(u, v, 0, 0, MW_W, MW_H, MW_CUT)));
            Paint(&p, Mixf(rimTop, rimLow, Clamp01(v / MW_H)),
                  Cover(ChamferDist(u, v, 1.2f, 1.2f, MW_W - 2.4f, MW_H - 2.4f, MW_CUT)));
            r = (u32)(p.r * (1 - hole) + 0.5f);
            g = (u32)(p.g * (1 - hole) + 0.5f);
            b = (u32)(p.b * (1 - hole) + 0.5f);
            a = (u32)(255 * (1 - p.t * (1 - hole)) + 0.5f);
            frame[j * MW_PIC_W + i] = r | g << 8 | b << 16 | a << 24;
            inside[j * MW_PIC_W + i] = (u8)(hole * 255 + 0.5f);
        }
    pic = (CtrMenuWindowPicture){frame, inside, MW_X, MW_Y, MW_W, MW_H, MW_MARGIN};
    return &pic;
}

/* ------------------------------------------------------------------------ */
/* The foot: which button does what                                         */
/* ------------------------------------------------------------------------ */

/* A button of the console, `size` high and as wide as its name asks: slate,
 * as what the bottom screen has to press. Returns its width. */
static int DrawKeyCap(const char *name, int x, int y, int size)
{
    const u8 *str = Ascii(name);
    bool8 one = name[1] == 0;
    int w = StrWidth(&sSmall, str) + 8, oy;

    if (w < 14)
        w = 14;
    oy = PlateEx(x, y, w, size, sSlate, PLATE_STATE_NORMAL, 0, 30, one ? 4 : 3, 0);
    StyledCentre(&sSmall, str, x + w / 2, TextY(oy, size, &sSmall) - (size < 14 ? 1 : 0), STYLE_WHITE);
    return w;
}

/* The +Control Pad's left and right, or up and down, on the same cap. */
static int DrawPadCap(bool8 across, int x, int y)
{
    int oy = PlateEx(x, y, 20, 13, sSlate, PLATE_STATE_NORMAL, 0, 30, 3, 0);
    u16 white = PackRgb(255, 255, 255);

    if (across)
    {
        DrawArrow(x + 4, oy + 3, -1, white);
        DrawArrow(x + 12, oy + 3, 1, white);
        return 20;
    }
    for (int i = 0; i < 3; ++i)
    {
        FillRect(x + 6 - i, oy + 4 + i, 2 * i + 1, 1, white);
        FillRect(x + 13 - i, oy + 8 - i, 2 * i + 1, 1, white);
    }
    return 20;
}

/* L and R at the ends of a row of tabs `w` wide, h high; what is left for
 * the tabs starts at *x, *w wide. Nothing on the bottom screen. */
#define KEY_CAP_W 14
static void TabKeys(int y, int h, int *x, int *w)
{
    if (!sMw)
        return;
    DrawKeyCap("L", *x, y + (h - KEY_CAP_W) / 2, KEY_CAP_W);
    DrawKeyCap("R", *x + *w - KEY_CAP_W, y + (h - KEY_CAP_W) / 2, KEY_CAP_W);
    *x += KEY_CAP_W + 3;
    *w -= 2 * (KEY_CAP_W + 3);
}

typedef struct
{
    const char *key;    /* "<>" the pad's left and right, "^v" its up and down */
    const char *text;
} Hint;
typedef struct
{
    Hint h[5];
    int n;
} Hints;

static void AddHint(Hints *h, const char *key, const char *text)
{
    if (h->n < (int)ARRAY_COUNT(h->h))
        h->h[h->n++] = (Hint){key, text};
}

#define HINT_MENU CTR_TEXT("MENU", "MENÚ", "MENU", "MENU", "MENU", "MENÜ", "メニュー")
#define HINT_BACK CTR_TEXT("BACK", "ATRÁS", "RETOUR", "INDIETRO", "VOLTAR", "ZURÜCK", "もどる")
#define HINT_CHOOSE CTR_TEXT("CHOOSE", "ELEGIR", "CHOISIR", "SCEGLI", "ESCOLHER", "WÄHLEN", "えらぶ")
#define HINT_CHANGE CTR_TEXT("CHANGE", "CAMBIAR", "CHANGER", "CAMBIA", "MUDAR", "ÄNDERN", "かえる")
#define HINT_TAB CTR_TEXT("TAB", "PESTAÑA", "ONGLET", "SCHEDA", "ABA", "REITER", "タブ")
#define HINT_NEXT_MON CTR_TEXT("NEXT POKéMON", "OTRO POKéMON", "AUTRE POKéMON", "ALTRO POKéMON", "OUTRO POKéMON", "ANDERES POKéMON", "つぎの ポケモン")
#define HINT_LIST CTR_TEXT("LIST", "LISTA", "LISTE", "ELENCO", "LISTA", "LISTE", "リスト")
#define HINT_PAGE CTR_TEXT("PAGE", "PÁGINA", "PAGE", "PAGINA", "PÁGINA", "SEITE", "ページ")
#define HINT_ZOOM "ZOOM"
#define HINT_MAP CTR_TEXT("MAP", "MAPA", "CARTE", "MAPPA", "MAPA", "KARTE", "マップ")
#define HINT_WILD CTR_TEXT("WILD", "SALVAJES", "SAUVAGES", "SELVATICI", "SELVAGENS", "WILDE", "やせい")
#define HINT_OPEN CTR_TEXT("OPEN", "ABRIR", "OUVRIR", "APRI", "ABRIR", "ÖFFNEN", "ひらく")
#define HINT_NO CTR_TEXT("NO", "NO", "NON", "NO", "NÃO", "NEIN", "いいえ")
#define HINT_CONFIRM CTR_TEXT("CONFIRM", "CONFIRMAR", "CONFIRMER", "CONFERMA", "CONFIRMAR", "BESTÄTIGEN", "けってい")
#define HINT_CANCEL CTR_TEXT("CANCEL", "CANCELAR", "ANNULER", "ANNULLA", "CANCELAR", "ABBRUCH", "やめる")

static void GameHints(const ViewState *s, Hints *h);
static void DrawGameTitle(const ViewState *s);
static void ShopHints(const ViewState *s, Hints *h);
static void TradeHints(const ViewState *s, Hints *h);
static void ChatHints(const ViewState *s, Hints *h);

/* What the buttons do in the section on show. */
static void WindowHints(const ViewState *s, Hints *h)
{
    u8 screen = s->mainMenu ? SCR_OPTION : s->screen;

    if (s->mainMenu && !s->menuOptions)
    {
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", CTR_TEXT("TITLE SCREEN", "PANTALLA DE TÍTULO", "ÉCRAN TITRE", "SCHERMATA TITOLO", "TELA DE TÍTULO",
                                 "TITELBILDSCHIRM", "タイトル"));
        return;
    }
    if (s->native || (s->mode != MODE_FIELD && !s->mainMenu))
    {
        GameHints(s, h);
        return;
    }
    switch (screen)
    {
    case SCR_MAP:
        if (s->mapFly)
        {
            if (s->flyCanFly)
                AddHint(h, "A", CTR_TEXT("FLY", "VOLAR", "VOLER", "VOLA", "VOAR", "FLIEGEN", "そらをとぶ"));
            AddHint(h, "L/R", HINT_ZOOM);
            AddHint(h, "B", HINT_CANCEL);
            return;
        }
        if (s->sz.on && !s->encView)
        {
            AddHint(h, "A", HINT_CHOOSE);
            AddHint(h, "B", HINT_MENU);
            return;
        }
        if (s->encView)
        {
            if (s->encTotal)
                AddHint(h, "A", s->encUncaught ? CTR_TEXT("SHOW ALL", "VER TODOS", "TOUT VOIR", "MOSTRA TUTTI", "VER TODOS", "ALLE ZEIGEN", "すべて みる")
                                           : CTR_TEXT("ONLY MISSING", "SOLO LOS QUE FALTAN", "MANQUANTS SEULS", "SOLO MANCANTI", "SÓ OS QUE FALTAM", "NUR FEHLENDE", "まだの ポケモン"));
            if (s->encPages > 1)
                AddHint(h, "L/R", CTR_TEXT("METHOD", "MÉTODO", "MÉTHODE", "METODO", "MÉTODO", "METHODE", "ばしょ"));
            if (s->sz.on)
            {
                AddHint(h, "B", HINT_BACK);     /* to the Safari Zone's panel */
                return;
            }
            AddHint(h, "SELECT", HINT_MAP);
        }
        else
        {
            if (s->flyNow == MAP_FLY_READY)
                AddHint(h, "A", CTR_TEXT("FLY", "VOLAR", "VOLER", "VOLA", "VOAR", "FLIEGEN", "そらをとぶ"));
            AddHint(h, "L/R", HINT_ZOOM);
            if (s->encOn)
                AddHint(h, "SELECT", HINT_WILD);
        }
        AddHint(h, "B", HINT_MENU);
        return;
    case SCR_CARD:
        if (s->cardView == CARD_VIEW_CARD)
        {
            AddHint(h, "A", CTR_TEXT("FLIP", "GIRAR", "RETOURNER", "GIRA", "VIRAR", "UMDREHEN", "うらがえす"));
            if (s->hasPass)
                AddHint(h, "SELECT", CTR_TEXT("PASS", "PASE", "PASSE", "PASS", "PASSE", "PASS", "パス"));
            AddHint(h, "B", HINT_MENU);
            return;
        }
        if (s->cardView == CARD_VIEW_PASS)
        {
            if (s->winFocus == WIN_PASS_MAP || s->winFocus == WIN_PASS_RECORD)
                AddHint(h, "A", HINT_OPEN);
            AddHint(h, "B", CTR_TEXT("CARD", "FICHA", "CARTE", "SCHEDA", "CARTÃO", "PASS", "カード"));
            return;
        }
        AddHint(h, "^v", HINT_CHOOSE);
        AddHint(h, "B", CTR_TEXT("PASS", "PASE", "PASSE", "PASS", "PASSE", "PASS", "パス"));
        return;
    case SCR_SAVE:
        if (s->saveStep == SAVE_DONE)
        {
            AddHint(h, "A", HINT_BACK);
            return;
        }
        if (s->saveStep == SAVE_SAVING)
            return;
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_MENU);
        return;
    case SCR_OPTION:
        if (s->optPopup == OPT_POPUP_CONFIRM)
        {
            AddHint(h, "A", HINT_CHOOSE);
            AddHint(h, "B", HINT_CANCEL);
            return;
        }
        if (s->optPopup != OPT_POPUP_NONE)
        {
            AddHint(h, "A", sHelpClose);
            return;
        }
        AddHint(h, "<>", HINT_CHANGE);
        AddHint(h, "L/R", HINT_PAGE);
        AddHint(h, "SELECT", CTR_TEXT("HELP", "AYUDA", "AIDE", "AIUTO", "AJUDA", "HILFE", "せつめい"));
        AddHint(h, "B", HINT_MENU);
        return;
    case SCR_NUZLOCKE:
        AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_MENU);
        return;
    }
}

/* Along the foot from the left; closer, then in the narrow font, when a
 * language's words need the room. */
static void DrawWindowFoot(const ViewState *s)
{
    Hints h = {.n = 0};
    const Font *font = &sSmall;
    int x = AREA_X, y = MW_FOOT_Y + 4, gap = 9;

    WindowHints(s, &h);
    for (int pass = 0; pass < 2; ++pass)
    {
        int need = -gap;

        for (int i = 0; i < h.n; ++i)
        {
            bool8 pad = h.h[i].key[0] == '<' || h.h[i].key[0] == '^';
            int cap = pad ? 20 : StrWidth(&sSmall, Ascii(h.h[i].key)) + 8;

            need += (cap < 14 ? 14 : cap) + 4 + StrWidth(font, Ascii(h.h[i].text)) + gap;
        }
        if (need <= AREA_W)
            break;
        gap = 6;
        if (sSmallNarrow.glyphs)
            font = &sSmallNarrow;
    }
    for (int i = 0; i < h.n; ++i)
    {
        const char *key = h.h[i].key;

        x += (key[0] == '<' || key[0] == '^' ? DrawPadCap(key[0] == '<', x, y) : DrawKeyCap(key, x, y, 13)) + 4;
        x = StyledStr(font, Ascii(h.h[i].text), x, TextY(y, 13, font) - 1, STYLE_WHITE) + gap;
    }
}

/* ------------------------------------------------------------------------ */
/* The header                                                               */
/* ------------------------------------------------------------------------ */

/* The main menu's: where the saved game goes on, or OPTION; no clock, as no
 * game runs yet. */
static void DrawMainMenuHeader(const ViewState *s)
{
    u8 name[32];
    const u8 *title = name;
    int oy = PlateEx(AREA_X, HEAD_Y, AREA_W, HEAD_H, sLight, PLATE_STATE_NORMAL, AREA_W - 10, 30, PlateCut(HEAD_H), 0);

    if (s->menuOptions)
        title = SectionName(SCR_OPTION);
    else
        GetMapName(name, s->mapsec, 0);
    TextIn(title, AREA_X, oy, AREA_W - 8, HEAD_H, &sNormal, 'l', STYLE_INK, 7);
}

/* The title and the clock as on the bottom screen; on the map with AREA WILD
 * LIST on, its two pages in the clock's place. */
static void DrawWindowHeader(const ViewState *s)
{
    if (s->winTitled)
    {
        DrawGameTitle(s);
        return;
    }
    if (TitleToggles(s) && !s->mapFly && !s->sz.on)
    {
        DrawTitle(s);
        for (int i = 0; i < 2; ++i)
        {
            bool8 here = (i == 1) == (s->encView != 0);
            int x = AREA_X + AREA_W - 140 + i * 71;
            int oy = Plate(x, HEAD_Y, 69, HEAD_H, here ? sEmerald : sLight, PLATE_STATE_NORMAL);

            TextIn(Ascii(i ? HINT_WILD : HINT_MAP), x, oy, 69, HEAD_H, &sNormal, 'c', here ? STYLE_WHITE : STYLE_INK, 4);
        }
        return;
    }
    if (s->mapFly)
        DrawFlyHeader(s);
    else
        DrawTitle(s);
    DrawClock(s);
}

#define HINT_ON CTR_TEXT("CONTINUE", "SEGUIR", "CONTINUER", "CONTINUA", "CONTINUAR", "WEITER", "つぎへ")
#define HINT_ACTIONS CTR_TEXT("ACTIONS", "ACCIONES", "ACTIONS", "AZIONI", "AÇÕES", "AKTIONEN", "こうどう")

static void PartyHints(const ViewState *s, Hints *h)
{
    const struct CtrPartyView *v = &s->pv;

    if (v->state == CTR_PARTY_VIEW_STATS || (v->message && !v->yesNo))
    {
        AddHint(h, "A", HINT_ON);
        return;
    }
    if (v->state == CTR_PARTY_VIEW_LIST && !v->yesNo && s->winTop && v->moving < 0)
    {
        AddHint(h, "A", HINT_ACTIONS);
        if (s->party[1].species)
            AddHint(h, "SELECT", CTR_TEXT("SWITCH", "MOVER", "ORDRE", "SPOSTA", "TROCAR", "TAUSCHEN", "いれかえる"));
        AddHint(h, "B", HINT_MENU);
        return;
    }
    /* A team to choose: START takes it, as A on CONFIRM. */
    if (v->confirm && v->state == CTR_PARTY_VIEW_LIST && !v->yesNo)
    {
        if (v->cursor == PARTY_SIZE)
            AddHint(h, "A", HINT_CONFIRM);
        else
        {
            AddHint(h, "A", HINT_CHOOSE);
            AddHint(h, "START", HINT_CONFIRM);
        }
        AddHint(h, "B", HINT_CANCEL);
        return;
    }
    AddHint(h, "A", s->inBattle && v->state == CTR_PARTY_VIEW_LIST && !v->yesNo
                    && gPartyMenu.action != PARTY_ACTION_USE_ITEM ? HINT_ACTIONS : HINT_CHOOSE);
    /* One has to go in after a faint: no way back but from its menu. */
    if (s->inBattle && v->state == CTR_PARTY_VIEW_LIST && gPartyMenu.action == PARTY_ACTION_SEND_OUT)
        return;
    AddHint(h, "B", v->yesNo && s->winTitled ? HINT_NO
                  : (v->moving >= 0 || s->winTitled) && v->state == CTR_PARTY_VIEW_LIST ? HINT_CANCEL : HINT_BACK);
}

static void SummaryHints(const ViewState *s, Hints *h)
{
    const struct CtrSummaryView *v = &s->sv;

    if (v->loading)
        return;
    if (v->movesMode == CTR_SUM_MOVES_HM)
    {
        AddHint(h, "A", HINT_ON);
        return;
    }
    if (v->movesMode != CTR_SUM_MOVES_VIEW)
    {
        if (v->movesMode == CTR_SUM_MOVES_REPLACE && v->minPage != v->maxPage)
            AddHint(h, "L/R", HINT_TAB);
        AddHint(h, "A", v->movesMode == CTR_SUM_MOVES_CHOOSE
                      ? CTR_TEXT("MOVE IT", "MOVER", "DÉPLACER", "SPOSTA", "MOVER", "BEWEGEN", "うごかす") : HINT_CHOOSE);
        AddHint(h, "B", v->movesMode == CTR_SUM_MOVES_SWITCH ? HINT_CANCEL : HINT_BACK);
        return;
    }
    AddHint(h, "L/R", HINT_TAB);
    if (v->canChangeMon)
        AddHint(h, "^v", HINT_NEXT_MON);
    if (v->page == 1 && CtrExtras_Get("ivs_evs"))
        AddHint(h, "A", CTR_TEXT("IVS/EVS", "IV/EV", "IV/EV", "IV/EV", "IV/EV", "IV/EV", "IV/EV"));
    else if (v->page >= 2)
        AddHint(h, "A", CTR_TEXT("DETAILS", "DETALLES", "DÉTAILS", "DETTAGLI", "DETALHES", "DETAILS", "くわしく"));
    AddHint(h, "B", s->winTitled ? HINT_BACK
                                 : CTR_TEXT("PARTY", "EQUIPO", "ÉQUIPE", "SQUADRA", "EQUIPE", "TEAM", "てもち"));
}

/* What A does with an item in the bag the game opened. */
static const char *BagGameAction(void)
{
    if (CtrPyramidBag_IsOpen())
        return HINT_CHOOSE;
    switch (gBagPosition.location)
    {
    case ITEMMENULOCATION_SHOP:
        return CTR_TEXT("SELL", "VENDER", "VENDRE", "VENDI", "VENDER", "VERKAUFEN", "うる");
    case ITEMMENULOCATION_ITEMPC:
        return CTR_TEXT("DEPOSIT", "DEJAR", "STOCKER", "DEPOSITA", "GUARDAR", "ABLEGEN", "あずける");
    case ITEMMENULOCATION_BERRY_TREE:
        return CTR_TEXT("PLANT", "PLANTAR", "PLANTER", "PIANTA", "PLANTAR", "PFLANZEN", "うえる");
    case ITEMMENULOCATION_PCBOX:
    case ITEMMENULOCATION_FAVOR_LADY:
        return CTR_TEXT("GIVE", "DAR", "DONNER", "DAI", "DAR", "GEBEN", "わたす");
    }
    return HINT_CHOOSE;
}

static void BagHints(const ViewState *s, Hints *h)
{
    const struct CtrBagView *v = &s->bv;

    switch (v->state)
    {
    case CTR_BAG_VIEW_LIST:
        AddHint(h, "A", v->item != ITEM_NONE && s->winTitled ? BagGameAction()
                      : v->item != ITEM_NONE && (s->winTop || s->inBattle) ? HINT_ACTIONS : HINT_CHOOSE);
        if (v->pocketSwitch)
            AddHint(h, "L/R", CTR_TEXT("POCKET", "BOLSILLO", "POCHE", "TASCA", "BOLSO", "TASCHE", "ポケット"));
        if (s->winTop || v->pyramid)
            AddHint(h, "SELECT", CTR_TEXT("MOVE", "MOVER", "DÉPLACER", "SPOSTA", "MOVER", "BEWEGEN", "いれかえる"));
        AddHint(h, "B", v->pyramid ? CTR_TEXT("CLOSE", "CERRAR", "FERMER", "CHIUDI", "FECHAR", "ZU", "とじる")
                      : s->winTop ? HINT_MENU : HINT_BACK);
        return;
    case CTR_BAG_VIEW_QUANTITY:
        AddHint(h, "^v", "-/+1");
        AddHint(h, "<>", "-/+10");
        AddHint(h, "A", "OK");
        AddHint(h, "B", HINT_CANCEL);
        return;
    case CTR_BAG_VIEW_MESSAGE:
        AddHint(h, "A", HINT_ON);
        return;
    }
    AddHint(h, "A", HINT_CHOOSE);
    AddHint(h, "B", v->state == CTR_BAG_VIEW_YESNO && s->winTitled ? HINT_NO
                  : v->state == CTR_BAG_VIEW_SWAP ? HINT_CANCEL : HINT_BACK);
}

static void DexHints(const ViewState *s, Hints *h)
{
    static const char *const search = CTR_TEXT("SEARCH", "BUSCAR", "CHERCHER", "CERCA", "BUSCAR", "SUCHEN", "さがす");
    const struct CtrDexView *v = &s->dx;

    switch (v->state)
    {
    case CTR_DEX_VIEW_LIST:
        AddHint(h, "A", CTR_TEXT("ENTRY", "DATOS", "FICHE", "SCHEDA", "DADOS", "EINTRAG", "くわしく"));
        AddHint(h, "L/R", HINT_PAGE);
        AddHint(h, "SELECT", search);
        AddHint(h, "B", v->searchResults ? HINT_BACK : HINT_MENU);
        return;
    case CTR_DEX_VIEW_INFO:
        AddHint(h, "L/R", HINT_TAB);
        AddHint(h, "^v", HINT_NEXT_MON);
        AddHint(h, "B", HINT_LIST);
        return;
    case CTR_DEX_VIEW_AREA:
    case CTR_DEX_VIEW_CRY:
    case CTR_DEX_VIEW_SIZE:
        AddHint(h, "L/R", HINT_TAB);
        if (v->state == CTR_DEX_VIEW_CRY)
            AddHint(h, "A", CTR_TEXT("PLAY CRY", "OÍR GRITO", "ÉCOUTER", "ASCOLTA", "OUVIR GRITO", "ABSPIELEN", "なきごえ"));
        AddHint(h, "B", "INFO");
        return;
    case CTR_DEX_VIEW_SEARCH:
        if (v->searchState == CTR_DEX_SEARCH_BUSY)
            return;
        if (v->searchState != CTR_DEX_SEARCH_CHOOSE)
        {
            AddHint(h, "A", HINT_ON);
            return;
        }
        if (s->winFocus < CTR_DEX_PARAMS)
            AddHint(h, "<>", HINT_CHANGE);
        else
            AddHint(h, "A", HINT_CHOOSE);
        AddHint(h, "B", HINT_LIST);
        return;
    case CTR_DEX_VIEW_CAUGHT:
        AddHint(h, "A", HINT_ON);
        return;
    }
    AddHint(h, "A", HINT_CHOOSE);
    AddHint(h, "B", HINT_BACK);
}

static void NamingHints(const ViewState *s, Hints *h)
{
    if (s->nm.state == CTR_NAMING_VIEW_MESSAGE)
    {
        AddHint(h, "A", HINT_ON);
        return;
    }
    AddHint(h, "A", HINT_CHOOSE);
    AddHint(h, "B", CTR_TEXT("DELETE", "BORRAR", "EFFACER", "CANCELLA", "APAGAR", "LÖSCHEN", "けす"));
    AddHint(h, "L/R", HINT_TAB);
    AddHint(h, "START", "OK");
}

static void ListHints(const ViewState *s, Hints *h);
static void GroupHints(const ViewState *s, Hints *h);
static void EasyChatHints(const ViewState *s, Hints *h);
static void FactoryHints(const ViewState *s, Hints *h);
static void ContestHints(Hints *h);

/* The PC's boxes: the game's picture, and its keys. */
static void StorageHints(const ViewState *s, Hints *h)
{
    AddHint(h, "A", HINT_CHOOSE);
    if (s->fm.count || !s->boxKeys)
    {
        AddHint(h, "B", HINT_BACK);
        return;
    }
    if (s->boxKeys & 2)
        AddHint(h, "SELECT", CTR_TEXT("CURSOR", "CURSOR", "CURSEUR", "CURSORE", "CURSOR", "CURSOR", "カーソル"));
    if (s->boxKeys & 4)
        AddHint(h, "START", CTR_TEXT("BOX NAME", "NOMBRE CAJA", "NOM BOÎTE", "NOME BOX", "NOME CAIXA", "BOXNAME", "ボックス めい"));
    AddHint(h, "B", CTR_TEXT("EXIT", "SALIR", "QUITTER", "ESCI", "SAIR", "ENDE", "やめる"));
}

/* The game's own screens in the window. */
static void GameHints(const ViewState *s, Hints *h)
{
    if (s->mode == MODE_NAMING)
    {
        if (s->chat)
            ChatHints(s, h);
        else
            NamingHints(s, h);
        return;
    }
    switch (s->native)
    {
    case NATIVE_PARTY: PartyHints(s, h); return;
    case NATIVE_SUMMARY: SummaryHints(s, h); return;
    case NATIVE_BAG: BagHints(s, h); return;
    case NATIVE_DEX: DexHints(s, h); return;
    case NATIVE_SHOP: ShopHints(s, h); return;
    case NATIVE_TRADE: TradeHints(s, h); return;
    case NATIVE_PC_ITEMS:
    case NATIVE_RELEARNER:
    case NATIVE_POKEBLOCKS:
    case NATIVE_MAILBOX:
    case NATIVE_DECOR: ListHints(s, h); return;
    case NATIVE_GROUP: GroupHints(s, h); return;
    case NATIVE_EASY_CHAT: EasyChatHints(s, h); return;
    case NATIVE_FACTORY: FactoryHints(s, h); return;
    case NATIVE_BLENDER:
        if (s->bl.state == CTR_BLENDER_PLAY)
            AddHint(h, "A", CTR_TEXT("BLEND", "MEZCLAR", "MIXER", "FRULLA", "MISTURAR", "MIXEN", "おす"));
        return;
    case NATIVE_CONTEST: ContestHints(h); return;
    case NATIVE_BLANK: return;
    }
    if (s->mode == MODE_WINDOW)
    {
        if (s->winKind == GAME_WIN_MAIL)
            AddHint(h, "B", HINT_BACK);
        else if (s->winKind == GAME_WIN_STORAGE)
            StorageHints(s, h);
        return;
    }
    if (s->mode == MODE_POKENAV)
    {
        AddHint(h, "A", HINT_OPEN);
        AddHint(h, "B", s->winTop ? HINT_MENU : HINT_BACK);
        return;
    }
    AddHint(h, "A", HINT_CHOOSE);
    AddHint(h, "B", HINT_BACK);
}
