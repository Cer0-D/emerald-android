/* Part of 3ds_bottom_ui.c: the Rental Pokemon screens (included after 3ds_bottom_easychat.inc). */

/*
 * Choosing three of six (the Pokemon as plates with their icon, name, types
 * and the order they were chosen in; SUMMARY and RENT / DESELECT) and, after a
 * win, swapping one (the three of the team, or of the beaten team, and the
 * game's own buttons). The question the game asks, and its message that a
 * Pokemon cannot be picked twice, are small dialogs. Every label is the game's
 * own string; a tap is carried out as the keys the game reads (CtrFactory_Act).
 *
 * Until the view has its Pokemon and every picture it shows is loaded (loaded)
 * only the header and empty plates are drawn, with no taps: the screen is up
 * from its first frame and the plates fill in with one redraw.
 */
enum
{
    FAC_HIT_MON = HIT_ROW,      /* + Pokemon */
    FAC_HIT_OPTION = HIT_ACTION, /* + the popup's option */
    FAC_HIT_BUTTON = HIT_ACTION + 8, /* + swapping: the button after the Pokemon */
};

/* In the single screen's menu window (sMw) the same, closer together. */
#define FAC_X (sMw ? 6 : 8)
#define FAC_W (sMw ? 288 : 304 + LAY_WIDE)
#define FAC_HEAD_Y (sMw ? HEAD_Y : 14)
#define FAC_HEAD_H (sMw ? HEAD_H : 26 + VIEW_EX(4))
#define FAC_MON_Y (sMw ? 38 : 44 + VIEW_EX(6))
#define FAC_MON_W (sMw ? 94 : 98 + LAY_WIDE / 3)
#define FAC_MON_H (sMw ? 68 : 72 + VIEW_EX(14))
#define FAC_MON_STEP_X (sMw ? 97 : 102 + LAY_WIDE / 3)
#define FAC_MON_STEP_Y (sMw ? 70 : 76 + VIEW_EX(16))
#define FAC_BUTTON_Y (sMw ? 180 : 200 + VIEW_EX(34))
#define FAC_BUTTON_H (22 + VIEW_EX(4))
#define FAC_ASK_X (sMw ? 30 : (W - 240) / 2)
#define FAC_ASK_Y (sMw ? 58 : 70 + VIEW_EX(18))

/* The front picture of a Pokemon: an UNOWN's letter is its own picture. */
static u16 FacPicSpecies(u16 species, u32 personality)
{
    if (species == SPECIES_UNOWN)
    {
        u16 letter = GetUnownLetterByPersonality(personality);

        return letter ? SPECIES_UNOWN_B + letter - 1 : SPECIES_UNOWN;
    }
    return species;
}

static void FacMonIcon(u16 species, u32 personality, int cx, int y)
{
    u16 iconSpecies = GetIconSpecies(species, personality);
    const u8 *tiles = MonIcon(iconSpecies, FALSE);
    u8 pal = gMonIconPaletteIndices[iconSpecies];

    if (tiles && pal < ARRAY_COUNT(sRes.monIconPal))
        DrawSprite(tiles, 4, 4, cx - 16, y, sRes.monIconPal[pal].c);
}

static void DrawFacMon(const ViewState *s, int i, int x, int y)
{
    const struct CtrFactoryView *v = &s->fac;
    u16 species = v->species[i];
    bool8 focus = v->phase != CTR_FAC_BUSY && v->cursor == i;
    int oy = Plate(x, y, FAC_MON_W, FAC_MON_H, sCreamPlate,
                   s->pressed == FAC_HIT_MON + i ? PLATE_STATE_PRESSED : focus ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
    u8 first = gSpeciesInfo[species].types[0], second = gSpeciesInfo[species].types[1];

    FacMonIcon(species, v->personality[i], x + FAC_MON_W / 2, oy + (sMw ? 4 : 6 + VIEW_EX(3)));
    TextIn(gSpeciesNames[species], x, oy + (sMw ? 35 : 38 + VIEW_EX(7)), FAC_MON_W, 12, &sSmall, 'c', STYLE_INK, 3);
    if (first == second)
        DrawTypeIcon(first, x + FAC_MON_W / 2 - 16, oy + (sMw ? 48 : 51 + VIEW_EX(10)));
    else
    {
        DrawTypeIcon(first, x + FAC_MON_W / 2 - 34, oy + (sMw ? 48 : 51 + VIEW_EX(10)));
        DrawTypeIcon(second, x + FAC_MON_W / 2 + 2, oy + (sMw ? 48 : 51 + VIEW_EX(10)));
    }
    if (v->order[i])
    {
        static u8 number[4];

        FillRect(x + FAC_MON_W - 22, oy + 5, 14, 14, PackRgb(28, 28, 24));
        FillRect(x + FAC_MON_W - 21, oy + 6, 12, 12, PackRgb(47, 143, 91));
        ConvertIntToDecimalStringN(number, v->order[i], STR_CONV_MODE_LEFT_ALIGN, 1);
        TextIn(number, x + FAC_MON_W - 22, oy + 5, 14, 14, &sSmall, 'c', STYLE_WHITE, 0);
    }
    AddHit(x, y, FAC_MON_W, FAC_MON_H, FAC_HIT_MON + i);
}

static void FacButton(const ViewState *s, int x, int w, u8 hit, Rgb colour, const u8 *text, bool8 focus)
{
    int oy = Plate(x, FAC_BUTTON_Y, w, FAC_BUTTON_H, colour,
                   s->pressed == hit ? PLATE_STATE_PRESSED : focus ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);

    TextIn(text, x, oy, w, FAC_BUTTON_H, &sSmall, 'c', colour.r == sCreamPlate.r ? STYLE_INK : STYLE_WHITE, 3);
    AddHit(x, FAC_BUTTON_Y, w, FAC_BUTTON_H, hit);
}

static int FacMonY(const struct CtrFactoryView *v, int i)
{
    return v->screen == CTR_FAC_SELECT ? FAC_MON_Y + (i / 3) * FAC_MON_STEP_Y : FAC_MON_Y + (sMw ? 36 : 32 + VIEW_EX(14));
}

/* The game's message that waits for A: any tap answers it. */
static void DrawFacInfo(const ViewState *s)
{
    const struct CtrFactoryView *v = &s->fac;
    int oy = Plate(FAC_ASK_X, FAC_ASK_Y, 240, 100, sCreamPlate, PLATE_STATE_NORMAL);
    Rgb green = {88, 192, 128};
    int by = Plate(FAC_ASK_X + 70, oy + 62, 100, 24, green, s->pressed == HIT_OK ? PLATE_STATE_PRESSED : PLATE_STATE_FOCUS);

    TextLines(v->question, FAC_ASK_X + 12, oy + 12, 216, 14, 3, &sNormal, STYLE_INK, TRUE);
    TextIn(Ascii("OK"), FAC_ASK_X + 70, by, 100, 24, &sSmall, 'c', STYLE_WHITE, 3);
    /* After the plates' zones, which it covers: the whole screen is the answer. */
    AddHit(0, 0, W, H, HIT_OK);
}

static void DrawFacQuestion(const ViewState *s)
{
    const struct CtrFactoryView *v = &s->fac;
    int oy = Plate(FAC_ASK_X, FAC_ASK_Y, 240, 104, sCreamPlate, PLATE_STATE_NORMAL);
    Rgb green = {88, 192, 128};

    TextLines(v->question, FAC_ASK_X + 12, oy + 12, 216, 14, 3, &sNormal, STYLE_INK, TRUE);
    {
        int y = oy + 56;
        int by = Plate(FAC_ASK_X + 16, y, 100, 24, green, s->pressed == HIT_YES ? PLATE_STATE_PRESSED
                                                 : v->yesNoCursor == 0 ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);

        TextIn(gText_Yes2, FAC_ASK_X + 16, by, 100, 24, &sSmall, 'c', STYLE_WHITE, 3);
        AddHit(FAC_ASK_X + 16, y, 100, 24, HIT_YES);
        by = Plate(FAC_ASK_X + 124, y, 100, 24, sCreamPlate, s->pressed == HIT_NO ? PLATE_STATE_PRESSED
                                                  : v->yesNoCursor == 1 ? PLATE_STATE_FOCUS : PLATE_STATE_NORMAL);
        TextIn(gText_No2, FAC_ASK_X + 124, by, 100, 24, &sSmall, 'c', STYLE_INK, 3);
        AddHit(FAC_ASK_X + 124, y, 100, 24, HIT_NO);
    }
}

/* The popup's three, the one its cursor is on drawn over the others. */
static void FacThree(const ViewState *s, const u8 *look, const u8 *take, const u8 *back)
{
    const u8 *const text[3] = {look, take, back};
    Rgb green = {88, 192, 128}, cream = {252, 245, 234};

    for (int k = 0; k < 3; ++k)
    {
        int i = (s->fac.menuCursor + 1 + k) % 3, x = FAC_X + i * FAC_MON_STEP_X;

        FacButton(s, x, i == 2 ? FAC_X + FAC_W - x : FAC_MON_W, FAC_HIT_OPTION + i, i == 1 ? green : cream, text[i],
                  i == s->fac.menuCursor);
    }
}

static void DrawFactory(const ViewState *s)
{
    const struct CtrFactoryView *v = &s->fac;
    Rgb green = {88, 192, 128}, cream = {252, 245, 234};
    int oy = Plate(FAC_X, FAC_HEAD_Y, FAC_W, FAC_HEAD_H, sCreamPlate, PLATE_STATE_NORMAL);
    bool8 menu = v->phase == CTR_FAC_MENU;

    if (!sMw)
        NameBackdrop();
    TextIn(v->screen == CTR_FAC_SELECT ? gText_RentalPkmn2 : gText_PkmnSwap, FAC_X, oy, FAC_W, FAC_HEAD_H, &sSmall, 'l', STYLE_INK, 10);
    if (!v->count || !v->loaded)
    {
        /* Nothing to say yet: the plates empty, and no zones to tap. */
        for (int i = 0; i < (v->screen == CTR_FAC_SELECT ? 6 : FRONTIER_PARTY_SIZE); ++i)
            Plate(FAC_X + (i % 3) * FAC_MON_STEP_X, FacMonY(v, i), FAC_MON_W, FAC_MON_H, sCreamPlate, PLATE_STATE_NORMAL);
        return;
    }
    if (v->screen == CTR_FAC_SELECT)
    {
        static u8 count[8];

        ConvertIntToDecimalStringN(count, v->chosen, STR_CONV_MODE_LEFT_ALIGN, 1);
        StringAppend(count, Ascii(" / 3"));
        TextIn(count, FAC_X, oy, FAC_W, FAC_HEAD_H, &sSmall, 'r', STYLE_GREEN, 10);
    }
    /* The ringed one last, over its neighbours. */
    for (int k = 0; k < v->count; ++k)
    {
        int i = v->cursor < v->count ? (v->cursor + 1 + k) % v->count : k;

        DrawFacMon(s, i, FAC_X + (i % 3) * FAC_MON_STEP_X, FacMonY(v, i));
    }
    if (v->phase == CTR_FAC_YESNO)
    {
        DrawFacQuestion(s);
        return;
    }
    if (v->phase == CTR_FAC_INFO)
    {
        DrawFacInfo(s);
        return;
    }
    if (v->screen == CTR_FAC_SELECT && menu)
    {
        /* The popup's three: the third closes it. */
        FacThree(s, gText_Summary, v->cursorChosen ? gText_Deselect : gText_Rent, gText_Others2);
    }
    else if (v->screen == CTR_FAC_SELECT)
    {
        FacButton(s, FAC_X, FAC_MON_W, FAC_HIT_OPTION + 0, cream, gText_Summary, FALSE);
        FacButton(s, FAC_X + FAC_MON_STEP_X, FAC_W - FAC_MON_STEP_X, FAC_HIT_OPTION + 1, green,
                  v->cursorChosen ? gText_Deselect : gText_Rent, FALSE);
    }
    else if (menu)
        FacThree(s, gText_Summary2, gText_Swap, gText_Rechoose);
    else
    {
        /* The game's buttons: CANCEL, and while choosing the new one PKMN FOR SWAP before it. */
        int half = (FAC_W - 4) / 2;

        for (int n = 0; n < v->buttons; ++n)
        {
            bool8 cancel = n == v->buttons - 1;

            FacButton(s, FAC_X + n * (half + 4), v->buttons == 1 ? FAC_W : half, FAC_HIT_BUTTON + n, cancel ? cream : green,
                      cancel ? gText_Cancel3 : gText_PkmnForSwap, v->cursor == FRONTIER_PARTY_SIZE + n);
        }
    }
}

static void FactoryTap(u8 id)
{
    const struct CtrFactoryView *v = &sShown.fac;

    if (id >= FAC_HIT_MON && id < FAC_HIT_MON + CTR_FAC_MONS)
        CtrFactory_Act(v->screen == CTR_FAC_SELECT ? CTR_FAC_ACT_CURSOR : CTR_FAC_ACT_SLOT, id - FAC_HIT_MON);
    else if (id >= FAC_HIT_OPTION && id < FAC_HIT_OPTION + 3)
        CtrFactory_Act(CTR_FAC_ACT_OPTION, id - FAC_HIT_OPTION);
    else if (id >= FAC_HIT_BUTTON && id < FAC_HIT_BUTTON + 2)
        CtrFactory_Act(CTR_FAC_ACT_SLOT, FRONTIER_PARTY_SIZE + (id - FAC_HIT_BUTTON));
    else if (id == HIT_OK)
        CtrFactory_Act(CTR_FAC_ACT_OK, 0);
    else if (id == HIT_YES)
        CtrFactory_Act(CTR_FAC_ACT_YES, 0);
    else if (id == HIT_NO)
        CtrFactory_Act(CTR_FAC_ACT_NO, 0);
}
