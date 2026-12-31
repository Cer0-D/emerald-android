/* Part of 3ds_bottom_ui.c: Easy Chat (included after 3ds_bottom_contest.inc). */

/*
 * The phrase on top as a grid of its words; under it, by what the game is
 * asking: its title and a hint; the groups (all of them at once) or the
 * alphabet; or the words of the group opened, twelve at a time (the page is
 * the view's own, CtrEasyChat_Page); or, for the Quiz Lady's question, its
 * title and the two buttons the game reads, A and B. Every button is a tap the
 * game takes as the keys it reads (CtrEasyChat_Act): the cursor on the top
 * screen moves as it would for the D-pad. A prompt's YES / NO are the game's
 * own menu, which the bottom screen draws in place of this.
 *
 * The hit ids stay apart from each other: slots 0-8, groups 0x10-0x25, the
 * side buttons 0x38-0x3D, words 0x50-0x5B, the footer 0x60-0x63, letters
 * 0x70-0x8F (row * 8 + column). At most 31 are in the table at once.
 */
enum
{
    EC_HIT_SLOT = 0x00,      /* + word of the phrase */
    EC_HIT_GROUP = 0x10,     /* + group, in the game's order */
    EC_HIT_MODE = 0x38,
    EC_HIT_DELETE,
    EC_HIT_PAGE_UP,
    EC_HIT_PAGE_DOWN,
    EC_HIT_BACK,
    EC_HIT_MESSAGE,
    EC_HIT_WORD = HIT_ROW,   /* + the word shown */
    EC_HIT_FOOTER = HIT_ACTION, /* + footer button */
    EC_HIT_LETTER = HIT_MOVE,   /* + row * 8 + column */
};

/* In the single screen's menu window (sMw) the same, closer together, over
 * the window's foot. */
#define EC_X (sMw ? 6 : 8)
#define EC_W (sMw ? 288 : 304 + LAY_WIDE)
#define EC_PHRASE_Y (sMw ? HEAD_Y : 16)
#define EC_FOOT_Y (sMw ? 182 : 202 + VIEW_EX(34))
#define EC_FOOT_H (20 + VIEW_EX(4))
#define EC_TITLE_H (40 + VIEW_EX(4))
#define EC_ASK_H (26 + VIEW_EX(4))
#define EC_BAR_H (16 + VIEW_EX(4))
#define EC_SHOWN CTR_EC_PAGE
#define EC_WORD_COLS 3

/* A line of the phrase: a quiz's five are closer in the window. */
#define EC_LINE(rows) (sMw && (rows) > 3 ? 11 : 14 + VIEW_EX(1))
/* With no keys under it the phrase has the room down to its title, on a taller canvas. */
#define EC_LARGE(v) (LAY_EXTRA && ((v)->state == CTR_EC_MAIN || (v)->state == CTR_EC_QUIZ || (v)->state == CTR_EC_MESSAGE))

static int EcPhraseHeight(const struct CtrEasyChatView *v)
{
    int rows = v->rows ? v->rows : 1;

    if (EC_LARGE(v))
        return EC_FOOT_Y - 4 - EC_PHRASE_Y - (v->state == CTR_EC_MAIN ? EC_TITLE_H + 6 : v->state == CTR_EC_QUIZ ? EC_ASK_H + 6 : 0);
    if (sMw && rows > 3)
        return 8 + rows * EC_LINE(rows);
    return 10 + rows * EC_LINE(rows) < 34 ? 34 : 10 + rows * EC_LINE(rows);
}

/* The tokens of one row of the alphabet (A B C... others), as the game prints them. */
static int EcLetterRow(int row, u8 tokens[8][12])
{
    static const u8 *const rows[4] = {gText_EasyChatKeyboard_ABCDEFothers, gText_EasyChatKeyboard_GHIJKL,
                                      gText_EasyChatKeyboard_MNOPQRS, gText_EasyChatKeyboard_TUVWXYZ};
    const u8 *p = rows[row & 3];
    int count = 0, len = 0;

    while (*p != EOS)
    {
        if (*p == EXT_CTRL_CODE_BEGIN)
        {
            if (len && count < 8)
            {
                tokens[count][len] = EOS;
                ++count;
            }
            len = 0;
            if (p[1] == EOS)
                break;
            p += 1 + GetExtCtrlCodeLength(p[1]);
            continue;
        }
        if (*p == CHAR_SPACE)
        {
            ++p;
            continue;
        }
        if (len < 11 && count < 8)
            tokens[count][len++] = *p;
        ++p;
    }
    if (len && count < 8)
    {
        tokens[count][len] = EOS;
        ++count;
    }
    return count;
}

static u8 EcState(const ViewState *s, u8 hit, bool8 focused)
{
    return s->pressed == hit ? PLATE_STATE_PRESSED : focused ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL;
}

/* A button of the plates' kind with a centred text. */
static void EcButton(const ViewState *s, int x, int y, int w, int h, u8 hit, Rgb colour, const u8 *text, bool8 focused)
{
    int oy = Plate(x, y, w, h, colour, EcState(s, hit, focused));

    TextIn(text, x, oy, w, h, &sSmall, 'c', colour.r == sCreamPlate.r && colour.g == sCreamPlate.g ? STYLE_INK : STYLE_WHITE, 2);
    AddHit(x, y, w, h, hit);
}

static void DrawEcPhrase(const ViewState *s, bool8 tappable, int ph)
{
    const struct CtrEasyChatView *v = &s->ec;
    int columns = v->columns ? v->columns : 1, rows = v->rows ? v->rows : 1;
    int cw = (EC_W - 16) / columns, ch = !EC_LARGE(v) ? EC_LINE(rows) : (ph - 14) / rows > 44 ? 44 : (ph - 14) / rows, oy = Plate(EC_X, EC_PHRASE_Y, EC_W, ph, sCreamPlate, PLATE_STATE_NORMAL);

    int top = EC_LARGE(v) ? (ph - 4 - rows * ch) / 2 : ch < 14 ? 3 : 5;
    const Font *font = EC_LARGE(v) ? &sNormal : &sSmall;

    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < columns; ++c)
        {
            int i = r * columns + c, x = EC_X + 8 + c * cw, y = oy + top + r * ch;
            bool8 here = v->mainRow == r && v->mainColumn == c;

            if (i >= v->maxWords)
                continue;
            if (here)
            {
                FillRect(x, y, cw - 2, ch - 1, PackRgb(255, 120, 40));
                FillRect(x + 2, y + 2, cw - 6, ch - 5, PackRgb(255, 233, 200));
            }
            if (v->phrase[i] == EC_EMPTY_WORD)
                TextIn(Ascii("--"), x, y, cw - 2, ch - 1, font, 'c', STYLE_GRAY, 1);
            else
                TextIn(v->phraseText[i], x, y, cw - 2, ch - 1, font, 'c', STYLE_INK, 1);
            if (tappable)
                AddHit(x, y, cw - 2, ch - 1, EC_HIT_SLOT + i);
        }
}

static void DrawEcFooter(const ViewState *s)
{
    const struct CtrEasyChatView *v = &s->ec;
    int n = v->footer, gap = 4, w = (EC_W - (n - 1) * gap) / n;
    Rgb colour[4] = {{232, 96, 72}, {252, 245, 234}, {88, 192, 128}, {88, 192, 128}};

    /* The labels are the game's own, whatever the language. */
    for (int i = 0; i < n; ++i)
    {
        if (v->footerText[i])
            EcButton(s, EC_X + i * (w + gap), EC_FOOT_Y, sMw && i == n - 1 ? EC_W - i * (w + gap) : w, EC_FOOT_H, EC_HIT_FOOTER + i, colour[i], v->footerText[i],
                     v->mainRow == v->rows && v->mainColumn == i);
    }
}

static void DrawEcGroups(const ViewState *s, int y0)
{
    const struct CtrEasyChatView *v = &s->ec;
    int avail = EC_FOOT_Y - (sMw ? 2 : 4) - y0, most = 21 + VIEW_EX(7), step = avail / 6 > most ? most : avail / 6, h = step - 3;

    int count = min(v->numGroups, CTR_EC_GROUPS), at = v->keyColumn >= 0 ? (v->keyRow + v->keyScroll) * 2 + v->keyColumn : -1;

    /* The ringed one last, over its neighbours: so for all three pages. */
    for (int k = 0; k < count; ++k)
    {
        int i = (at + 1 + k) % count, w = (EC_W - 12) / 4, x = EC_X + (i & 3) * (w + 4), y = y0 + (i >> 2) * step;
        bool8 here = i == at;

        EcButton(s, x, y, w, h, EC_HIT_GROUP + i, sCreamPlate, v->group[i], here);
    }
}

static void DrawEcAlphabet(const ViewState *s, int y0)
{
    const struct CtrEasyChatView *v = &s->ec;
    int avail = EC_FOOT_Y - 4 - y0, most = 30 + VIEW_EX(13), room = LAY_EXTRA ? avail + 3 : avail, step = room / 4 > most ? most : room / 4, h = step - 3;

    for (int pass = 0; pass < 2; ++pass)
        for (int r = 0; r < 4; ++r)
        {
            u8 tokens[8][12];
            int n = EcLetterRow(r, tokens);

            for (int c = 0; c < n && c < 7; ++c)
            {
                /* Seven columns; the first row's last is "others", out to the plates' edge. */
                bool8 others = c == 6 && r == 0, here = v->keyColumn == c && v->keyRow == r;
                int x = EC_X + c * ((sMw ? 41 : 43) + LAY_WIDE / 7), w = others ? EC_X + EC_W - x : (sMw ? 37 : 40) + LAY_WIDE / 7;

                if (here == pass)
                    EcButton(s, x, y0 + r * step, w, h, EC_HIT_LETTER + r * 8 + c, sCreamPlate, tokens[c], here);
            }
        }
}

/* The page's arrow, drawn: no font has one of its size for both ways. */
static void EcArrow(int x, int y, int w, bool8 down)
{
    for (int r = 0; r < 4; ++r)
        FillRect(x + w / 2 - 1 - r, y + (down ? 8 + VIEW_EX(2) - r : 5 + VIEW_EX(2) + r), 2 + 2 * r, 1, PackRgb(72, 72, 80));
}

static void DrawEcWords(const ViewState *s, int y0)
{
    const struct CtrEasyChatView *v = &s->ec;
    int cursor = v->wordRow * 2 + v->wordColumn, first = v->first, shown, at, oy, w = sMw ? 162 : 172 + LAY_WIDE * 3 / 5;
    u8 text[CTR_EC_TEXT];
    int avail = EC_FOOT_Y - 4 - (y0 + EC_BAR_H + 4), most = 24 + VIEW_EX(12), step = avail / 4 > most ? most : avail / 4;

    /* The window's page is the one the cursor is on (EasyChatWindowKeys). */
    if (sMw)
        first = cursor / EC_SHOWN * EC_SHOWN;
    shown = min(EC_SHOWN, v->numWords - first);
    at = cursor >= first && cursor < first + shown ? cursor - first : -1;
    oy = Plate(EC_X, y0, w, EC_BAR_H, sEmerald, PLATE_STATE_NORMAL);
    if (v->groupOpen)
        TextIn(v->groupOpen, EC_X, oy, w, EC_BAR_H, &sSmall, 'c', STYLE_WHITE, 3);
    for (int down = 0; down < 2; ++down)
    {
        int x = EC_X + w + 4 + down * ((sMw ? 62 : 64) + LAY_WIDE / 5), aw = down ? EC_X + EC_W - x : 60 + LAY_WIDE / 5;
        u8 hit = down ? EC_HIT_PAGE_DOWN : EC_HIT_PAGE_UP;

        oy = Plate(x, y0, aw, EC_BAR_H, sCreamPlate, EcState(s, hit, FALSE));
        EcArrow(x, oy, aw, down);
        AddHit(x, y0, aw, EC_BAR_H, hit);
    }
    for (int k = 0; k < shown; ++k)
    {
        int i = (at + 1 + k) % shown, ww = (EC_W - 8) / EC_WORD_COLS, x = EC_X + (i % EC_WORD_COLS) * (ww + 4), y = y0 + EC_BAR_H + 4 + (i / EC_WORD_COLS) * step;

        CtrEasyChat_WordText(first + i, text);
        EcButton(s, x, y, ww, step - 3, EC_HIT_WORD + i, sCreamPlate, text, i == at);
    }
}

static void DrawEasyChat(const ViewState *s)
{
    const struct CtrEasyChatView *v = &s->ec;
    int ph = EcPhraseHeight(v), y0 = EC_PHRASE_Y + ph + (sMw ? 5 : 6);
    Rgb red = {232, 96, 72}, green = {88, 192, 128}, cream = {252, 245, 234};

    if (!sMw)
        NameBackdrop();
    DrawEcPhrase(s, v->state == CTR_EC_MAIN, ph);
    if (v->state == CTR_EC_QUIZ)
    {
        int oy = Plate(EC_X, y0, EC_W, EC_ASK_H, sEmerald, PLATE_STATE_NORMAL);

        if (v->title)
            TextIn(v->title, EC_X, oy + VIEW_EX(5), EC_W, 18, &sNormal, 'c', STYLE_WHITE, 6);
        EcButton(s, EC_X, EC_FOOT_Y, sMw ? 142 : WW8(8, 146), EC_FOOT_H, EC_HIT_BACK, cream, gText_Cancel5, FALSE);
        EcButton(s, sMw ? 152 : WX8(158), EC_FOOT_Y, sMw ? 142 : WW8(158, 154), EC_FOOT_H, EC_HIT_MESSAGE, green, gText_Answer, FALSE);
    }
    else if (v->state == CTR_EC_MAIN)
    {
        int oy = Plate(EC_X, y0, EC_W, EC_TITLE_H, sEmerald, PLATE_STATE_NORMAL);

        if (v->title)
            TextIn(v->title, EC_X, oy + 2 + VIEW_EX(2), EC_W, 18, &sNormal, 'c', STYLE_WHITE, 6);
        TextIn(sMw ? Ascii(CTR_TEXT("Choose a word to change it", "Elige una palabra para cambiarla",
                                    "Choisissez un mot à changer", "Scegli una parola da cambiare",
                                    "Escolha uma palavra para mudá-la", "Wort zum Ändern wählen", "かえる ことばを えらんでください"))
                   : Ascii(CTR_TEXT("Touch a word to change it", "Toca una palabra para cambiarla", "Touchez un mot pour le changer",
                              "Tocca una parola per cambiarla", "Toque numa palavra para mudá-la",
                              "Wort antippen zum Ändern", "ことばをタッチ")),
               EC_X, oy + 20 + VIEW_EX(3), EC_W, 14, &sSmall, 'c', STYLE_SOFT, 6);
        DrawEcFooter(s);
    }
    else if (v->state == CTR_EC_KEYBOARD)
    {
        if (v->alphabet)
            DrawEcAlphabet(s, y0);
        else
            DrawEcGroups(s, y0);
        EcButton(s, EC_X, EC_FOOT_Y, sMw ? 81 : WW8(8, 86), EC_FOOT_H, EC_HIT_DELETE, red,
                 Ascii(CTR_TEXT("DELETE", "BORRAR", "EFFACER", "CANCELLA", "APAGAR", "LÖSCHEN", "けす")), v->keyColumn == -1 && v->keyRow == 1);
        EcButton(s, sMw ? 91 : WX8(98), EC_FOOT_Y, sMw ? 81 : WW8(98, 86), EC_FOOT_H, EC_HIT_MODE, cream,
                 v->alphabet ? Ascii(CTR_TEXT("GROUPS", "GRUPOS", "GROUPES", "GRUPPI", "GRUPOS", "GRUPPEN", "グループ"))
                             : Ascii("A-Z"), v->keyColumn == -1 && v->keyRow == 0);
        EcButton(s, sMw ? 176 : WX8(188), EC_FOOT_Y, sMw ? 118 : WW8(188, 124), EC_FOOT_H, EC_HIT_BACK, green, gText_Cancel2, v->keyColumn == -1 && v->keyRow == 2);
    }
    else if (v->state == CTR_EC_WORDS_PAGE)
    {
        DrawEcWords(s, y0);
        EcButton(s, EC_X, EC_FOOT_Y, EC_W, EC_FOOT_H, EC_HIT_BACK, cream,
                 Ascii(CTR_TEXT("BACK", "ATRÁS", "RETOUR", "INDIETRO", "VOLTAR", "ZURÜCK", "もどる")), FALSE);
    }
    else if (v->state == CTR_EC_MESSAGE)
    {
        EcButton(s, EC_X, EC_FOOT_Y, EC_W, EC_FOOT_H, EC_HIT_MESSAGE, green,
                 Ascii(CTR_TEXT("OK", "ACEPTAR", "OK", "OK", "OK", "OK", "OK")), FALSE);
    }
}

static void EasyChatTap(u8 id)
{
    const struct CtrEasyChatView *v = &sShown.ec;

    if (id < EC_HIT_SLOT + CTR_EC_WORDS)
        CtrEasyChat_Act(CTR_EC_ACT_SLOT, id - EC_HIT_SLOT);
    else if (id >= EC_HIT_GROUP && id < EC_HIT_GROUP + CTR_EC_GROUPS)
        CtrEasyChat_Act(CTR_EC_ACT_GROUP, id - EC_HIT_GROUP);
    else if (id >= EC_HIT_LETTER && id < EC_HIT_LETTER + 32)
        CtrEasyChat_Act(CTR_EC_ACT_LETTER, id - EC_HIT_LETTER);
    else if (id >= EC_HIT_WORD && id < EC_HIT_WORD + EC_SHOWN)
        CtrEasyChat_Act(CTR_EC_ACT_WORD, v->first + (id - EC_HIT_WORD));
    else if (id >= EC_HIT_FOOTER && id < EC_HIT_FOOTER + 4)
        CtrEasyChat_Act(CTR_EC_ACT_FOOTER, id - EC_HIT_FOOTER);
    else if (id == EC_HIT_MODE)
        CtrEasyChat_Act(CTR_EC_ACT_KB_MODE, 0);
    else if (id == EC_HIT_DELETE)
        CtrEasyChat_Act(CTR_EC_ACT_KB_DELETE, 0);
    else if (id == EC_HIT_BACK)
        CtrEasyChat_Act(CTR_EC_ACT_BACK, v->state);
    else if (id == EC_HIT_MESSAGE)
        CtrEasyChat_Act(CTR_EC_ACT_MESSAGE, v->state);
    else if (id == EC_HIT_PAGE_UP)
        CtrEasyChat_Page(-1);
    else if (id == EC_HIT_PAGE_DOWN)
        CtrEasyChat_Page(1);
}
