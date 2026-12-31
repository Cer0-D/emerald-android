/* Part of 3ds_bottom_ui.c: the canvas the screen is drawn on and what writes to it. */

/* ------------------------------------------------------------------------ */
/* Canvas                                                                   */
/* ------------------------------------------------------------------------ */

/*
 * The canvas, in framebuffer layout, is what gets copied to the screen. The
 * big static pictures behind each view (the backdrop, the Hoenn map in its
 * window, the game's window) are made once into caches of the same layout, so a redraw
 * starts with a memcpy instead of re-decoding tens of thousands of pixels.
 * Views draw in content coordinates; sOX moves them (battle menus centre the
 * 240-wide views in the whole screen).
 */
static u16 sCanvas[W_MAX * H_MAX] __attribute__((aligned(32)));
static u16 *sDst = sCanvas;
static int sOX;
/*
 * sOY moves views down as sOX moves them across: a canvas taller than the
 * 3DS's 240 rows (CTR_BOTTOM_EXTRA, the Thor's bottom display) centres in its
 * content area the views laid out for 240, between the header at the top and
 * the dock at the foot. Zero on the 3DS.
 */
static int sOY;

/*
 * The sections in a single screen's menu window (3ds_bottom_window.inc)
 * instead of on the bottom screen: the same views, on a part of this canvas,
 * laid out for its size (AREA_* and what follows from LAY_EXTRA) and for
 * buttons only. Set for a whole frame, before its snapshot.
 */
static bool8 sMw;
static u8 sWinFocus;
/* The map there: alone in the middle, beside the wild Pokemon's column, or
 * zoomed in over the whole width (RMAP_*). */
enum { WIN_MAP_ALONE, WIN_MAP_WILD, WIN_MAP_ZOOM };
static u8 sWinMap;
/* The Frontier Pass: its two buttons, then what it only describes. */
enum { WIN_PASS_MAP, WIN_PASS_RECORD, WIN_PASS_POINTS, WIN_PASS_SYMBOL /* + facility */ };
/* NUZLOCKE: the area's three, the party, the two marks. */
enum { WIN_NUZ_STATUS, WIN_NUZ_SLOT = 3, WIN_NUZ_FALLEN = 9, WIN_NUZ_FAINTED, WIN_NUZ_COUNT, WIN_NONE = 200 };
/* The canvas's rows over the 3DS's 240 that the views have: none in the window. */
#define LAY_EXTRA (sMw ? 0 : CTR_BOTTOM_EXTRA)
/* n of a taller canvas's 40 extra rows (none on the 3DS): how much a view
 * laid out for 240 rows grows, or moves, to use all its room. */
#define VIEW_EX(n) ((n) * LAY_EXTRA / 40)
/* The same, no more than on the Thor's canvas - for what gives way there, a
 * gap or a line's room, which another canvas's rows would take too far - and
 * the part of it past the Thor's. */
#define VIEW_LESS(n) ((n) * min(LAY_EXTRA, 40) / 40)
#define VIEW_PAST(n) (LAY_EXTRA > 40 ? (n) * (LAY_EXTRA - 40) / 40 : 0)
/* The canvas's columns over the 3DS's 320 that the views have: none in the
 * window. WX(x) is where column x of a view laid out for 320 goes on a wider
 * canvas, its edges (4 and 316) as far from the screen's; WW the width there
 * of what is w wide at x. Both change nothing on a canvas 320 wide. */
#define LAY_WIDE (sMw ? 0 : CTR_BOTTOM_WIDE)
#define WX(x) ((x) + ((x) - 4) * LAY_WIDE / 312)
#define WW(x, w) (WX((x) + (w)) - WX(x))
/* The same for the views with no dock, whose edges are 8 and 312. */
#define WX8(x) ((x) + ((x) - 8) * LAY_WIDE / 304)
#define WW8(x, w) (WX8((x) + (w)) - WX8(x))
/* A view over the content area's whole width, as Android's bottom screens
 * have them all: not in the 3DS's frame, nor in the window. VX(n): n more
 * pixels across there. */
#ifdef PLATFORM_ANDROID
#define LAY_FULL (!sMw)
/* The bag's rows on it: the game's eight on the 3DS's height, ten on the Thor's. */
#define LIVE_BAG_ROWS min(8 + CTR_BOTTOM_EXTRA / 20, CTR_BAG_ROWS)
#else
#define LAY_FULL 0
#define LIVE_BAG_ROWS CTR_BAG_ROWS
#endif
#define VX(n) (LAY_FULL ? (n) : 0)

/* The menu's backdrop; the party menu's background, under a battle without
 * its art; the backdrop with the map's window; with the game's window; and
 * CACHE_BATTLE, the battle art's backdrop itself, in this layout already; the
 * menu window, bare and with the game's window in it. */
enum { CACHE_MENU, CACHE_WIDE, CACHE_MAP, CACHE_GAME, CACHE_BATTLE, CACHE_WINDOW, CACHE_WINDOW_GAME, CACHE_COUNT };
static u16 *sCache[CACHE_COUNT];

/*
 * A redraw that changes one part of the screen - a button pressed, a cursor
 * moved, an HP bar draining, an option's value - draws only that part: every
 * writer below keeps inside this clip (screen pixels, after sOX), the cache
 * is copied in only for it, and only it is sent to the screen. The whole
 * screen is the default.
 */
static int sClipX0, sClipY0, sClipX1 = CTR_BOTTOM_WIDTH_START, sClipY1 = CTR_BOTTOM_HEIGHT_START;

static bool8 ClipIsFull(void)
{
    return sClipX0 == 0 && sClipY0 == 0 && sClipX1 == W && sClipY1 == H;
}

static void CopyCache(int which)
{
    if (ClipIsFull())
    {
        if (sCache[which])
            memcpy(sCanvas, sCache[which], CANVAS_BYTES);
        else
            memset(sCanvas, 0, CANVAS_BYTES);
        return;
    }
    /* Whole columns side by side are one run: a single copy (a page of the
     * options redraws the whole content area). */
    if (sClipY0 == 0 && sClipY1 == H && sClipX0 < sClipX1)
    {
        if (sCache[which])
            memcpy(sCanvas + sClipX0 * H, sCache[which] + sClipX0 * H, (size_t)(sClipX1 - sClipX0) * H * sizeof(u16));
        else
            memset(sCanvas + sClipX0 * H, 0, (size_t)(sClipX1 - sClipX0) * H * sizeof(u16));
        return;
    }
    /* A column runs bottom-to-top: rows [y0, y1) are one contiguous run. */
    for (int x = sClipX0; x < sClipX1; ++x)
    {
        u16 *dst = sCanvas + x * H + (H - sClipY1);

        if (sCache[which])
            memcpy(dst, sCache[which] + x * H + (H - sClipY1), (size_t)(sClipY1 - sClipY0) * sizeof(u16));
        else
            memset(dst, 0, (size_t)(sClipY1 - sClipY0) * sizeof(u16));
    }
}

static inline void Put(int x, int y, u16 c)
{
    x += sOX;
    y += sOY;
    if (x < sClipX0 || x >= sClipX1 || y < sClipY0 || y >= sClipY1)
        return;
    sDst[x * H + (H - 1 - y)] = c;
}

static void FillRect(int x, int y, int w, int h, u16 c)
{
    int x0 = x + sOX, x1 = x0 + w, y0 = y + sOY, y1 = y0 + h;

    if (x0 < sClipX0) x0 = sClipX0;
    if (x1 > sClipX1) x1 = sClipX1;
    if (y0 < sClipY0) y0 = sClipY0;
    if (y1 > sClipY1) y1 = sClipY1;
    for (int cx = x0; cx < x1; ++cx)
    {
        u16 *p = sDst + cx * H + (H - y1);
        for (int n = y1 - y0; n > 0; --n)
            *p++ = c;
    }
}

/* Black at half opacity over what is there: each RGB565 channel halved. */
static void ShadeRect(int x, int y, int w, int h)
{
    int x0 = x + sOX, x1 = x0 + w, y0 = y + sOY, y1 = y0 + h;

    if (x0 < sClipX0) x0 = sClipX0;
    if (x1 > sClipX1) x1 = sClipX1;
    if (y0 < sClipY0) y0 = sClipY0;
    if (y1 > sClipY1) y1 = sClipY1;
    for (int cx = x0; cx < x1; ++cx)
    {
        u16 *p = sDst + cx * H + (H - y1);
        for (int n = y1 - y0; n > 0; --n, ++p)
            *p = (*p >> 1) & 0x7BEF;
    }
}

static u16 Rgb565(u16 bgr)
{
    u16 r = bgr & 31, g = (bgr >> 5) & 31, b = (bgr >> 10) & 31;
    return (r << 11) | (((g << 1) | (g >> 4)) << 5) | b;
}


typedef struct { u16 c[16]; } Pal;

static void ToPals(Pal *dst, const u16 *src, int count)
{
    for (int p = 0; p < count; ++p)
        for (int i = 0; i < 16; ++i)
            dst[p].c[i] = Rgb565(src[p * 16 + i]);
}

/*
 * A 4bpp 8x8 tile; colour 0 is transparent, as on the GBA. This is where a
 * redraw spends its time, so a tile fully on screen is written straight into
 * its columns: pixel (x, y) is canvas[x * H + H - 1 - y], so one step right
 * is +H and one step down is -1.
 */
static void DrawTile(const u8 *tile, int x, int y, const u16 *pal, bool8 hflip, bool8 vflip)
{
    int sx0 = x + sOX, sy0 = y + sOY;

    if (sx0 >= sClipX1 || sy0 >= sClipY1 || sx0 + 8 <= sClipX0 || sy0 + 8 <= sClipY0)
        return;
    if (sx0 >= sClipX0 && sy0 >= sClipY0 && sx0 + 8 <= sClipX1 && sy0 + 8 <= sClipY1)
    {
        u16 *origin = sDst + sx0 * H + (H - 1 - sy0);
        for (int py = 0; py < 8; ++py)
        {
            const u8 *row = tile + (vflip ? 7 - py : py) * 4;
            u32 bits = row[0] | (row[1] << 8) | (row[2] << 16) | ((u32)row[3] << 24);
            u16 *p = origin - py;

            if (!bits)
                continue;
            for (int px = 0; px < 8; ++px, bits >>= 4)
            {
                u8 v = bits & 15;
                if (v)
                    p[(hflip ? 7 - px : px) * H] = pal[v];
            }
        }
        return;
    }
    for (int py = 0; py < 8; ++py)
    {
        const u8 *row = tile + (vflip ? 7 - py : py) * 4;
        for (int px = 0; px < 8; ++px)
        {
            int sx = hflip ? 7 - px : px;
            u8 v = (row[sx >> 1] >> ((sx & 1) * 4)) & 15;
            if (v)
                Put(x + px, y + py, pal[v]);
        }
    }
}

/* A sprite in the GBA's one-dimensional tile layout. */
static void DrawSprite(const u8 *tiles, int wt, int ht, int x, int y, const u16 *pal)
{
    for (int ty = 0; ty < ht; ++ty)
        for (int tx = 0; tx < wt; ++tx)
            DrawTile(tiles + (ty * wt + tx) * 32, x + tx * 8, y + ty * 8, pal, FALSE, FALSE);
}

/* A text background tilemap entry: tile, flips and palette bank. */
static void DrawMapEntry(const u8 *tiles, u32 tileCount, u16 e, int x, int y, const Pal *pals)
{
    u32 tile = e & 0x3FF;

    if (tiles && tile < tileCount)
        DrawTile(tiles + tile * 32, x, y, pals[e >> 12].c, (e >> 10) & 1, (e >> 11) & 1);
}

static void DrawTypeIcon(u8 type, int x, int y);
static void DrawCategoryIcon(u16 move, int x, int y);
