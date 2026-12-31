/*
 * The two backdrops - the menu's and the battle menus' - at any size
 * (included by 3ds_bottom_ui.c, Android only).
 *
 * romfs/bottom/menu.bin and battle.bin have them drawn smooth, ahead, at the
 * Ayn Thor's 320x280 (scripts/gen_menu_art.py, gen_battle_art.py's
 * backdrop()); on a canvas of another size they are drawn here, once each
 * time it changes: the scripts' layers in the scripts' order, each shape's
 * coverage from its distance to the pixel, as the plates (3ds_bottom_plate.inc).
 * What is in the middle stays its size, what follows the edges follows them.
 */

/* Pillow's radial gradient, 1.3 by 1.5 times the canvas, as the vignette's. */
static float Vignette(float u, float v)
{
    float x = (u - W * 0.5f) * 256.0f / (W * 1.3f), y = (v - H * 0.5f) * 256.0f / (H * 1.5f);
    float d = 2.0f * sqrtf(x * x + y * y);

    return Clamp01(((d > 255.0f ? 255.0f : d) - 120.0f) * 2.0f / 255.0f);
}

static inline float Maxf(float a, float b) { return a > b ? a : b; }
static inline float Minf(float a, float b) { return a < b ? a : b; }

static u16 PackPx(const Px *p)
{
    int r = (int)(p->r + 0.5f), g = (int)(p->g + 0.5f), b = (int)(p->b + 0.5f);

    return ((r * 31 + 127) / 255) << 11 | ((g * 63 + 127) / 255) << 5 | ((b * 31 + 127) / 255);
}

/* Distance to the segment a - b, less half a line's width. */
static float SegDist(float u, float v, float ax, float ay, float bx, float by, float half)
{
    float dx = bx - ax, dy = by - ay, t = Clamp01(((u - ax) * dx + (v - ay) * dy) / (dx * dx + dy * dy));

    dx = u - (ax + dx * t);
    dy = v - (ay + dy * t);
    return sqrtf(dx * dx + dy * dy) - half;
}

/* ------------------------------------------------------------------ menu */

#define GEM_W 196.0f
#define GEM_H 150.0f

static float GemOcto(float u, float v, float less, float cut)
{
    return ChamferDist(u, v, -(GEM_W - less) / 2, -(GEM_H - less) / 2, GEM_W - less, GEM_H - less, cut);
}

/* The step-cut emerald's lines at (u, v) from its centre. */
static float GemLines(float u, float v)
{
    /* The facet lines between the outer octagon's corners and the table's: one quarter, mirrored. */
    const float ow = (GEM_W - 16) / 2, oh = (GEM_H - 16) / 2, iw = (GEM_W - 52) / 2, ih = (GEM_H - 52) / 2;
    float a = fabsf(u), b = fabsf(v), s;

    if (GemOcto(u, v, 0, 44) > 2.0f)
        return 0.0f;
    s = Minf(Cover(GemOcto(u, v, 0, 44)), 1.0f - Cover(GemOcto(u, v, 16, 38)));
    s = Maxf(s, Minf(Cover(GemOcto(u, v, 52, 24)), 1.0f - Cover(GemOcto(u, v, 62, 20))));
    s = Maxf(s, Cover(SegDist(a, b, ow - 38, oh, iw - 24, ih, 1.5f)));
    return Maxf(s, Cover(SegDist(a, b, ow, oh - 38, iw, ih - 24, 1.5f)));
}

/* The menu's backdrop into dst (the canvas' layout), rows [y0, H) of columns
 * `rows` long; the dock's band at its foot, or none. */
static void DrawMenuBackdrop(u16 *dst, int y0, int rows, bool8 dock)
{
    static const float gradT[3] = {0, 0.55f, 1};
    static const Rgbf grad[3] = {{168, 226, 190}, {146, 212, 172}, {118, 192, 148}};
    static const Rgbf white = {255, 255, 255}, black = {0, 0, 0}, vignette = {70, 140, 104}, lattice = {236, 250, 240},
                      table = {150, 230, 180}, face = {120, 196, 152}, lipLow = {236, 252, 242}, lipHigh = {72, 144, 106},
                      mint = {160, 224, 184}, stripTop = {14, 40, 30}, stripLow = {24, 72, 56}, dockLow = {10, 32, 24};
    const float cx = W / 2, cy = 117 + CTR_BOTTOM_EXTRA / 2;

    for (int x = 0; x < W; ++x)
        for (int y = y0; y < H; ++y)
        {
            float u = x + 0.5f, v = y + 0.5f, gu = u - cx, gv = v - cy;
            int lx = x & 7, ly = y & 7;
            Rgbf base = Ramp(gradT, grad, 3, v / H);
            Px p = {0, base.r, base.g, base.b};

            Paint(&p, vignette, 0.35f * Vignette(u, v));
            if (ly < 4 ? lx == 4 + ly || lx == 3 - ly : lx == 11 - ly || lx == ly - 4)
                Paint(&p, lattice, 0.22f * 0.25f);
            if (fabsf(gu) < GEM_W / 2 + 2 && fabsf(gv) < GEM_H / 2 + 2)
            {
                float s = GemLines(gu, gv), up = GemLines(gu, gv - 1), down = GemLines(gu, gv + 1);
                /* The gloss on its table: (-40, -30), (-4, -30), (-30, 6), (-48, 6), blurred 3. */
                float d = Maxf(Maxf(-30 - gv, gv - 6), Maxf((-40 - gu - (gv + 30) * (8.0f / 36)) * 0.976f,
                                                            (gu + 4 + (gv + 30) * (26.0f / 36)) * 0.811f));

                Paint(&p, table, 0.07f * Cover(GemOcto(gu, gv, 62, 20)));
                Paint(&p, face, 0.7f * s);
                Paint(&p, lipLow, 0.56f * Clamp01(up - s));
                Paint(&p, lipHigh, 0.56f * Clamp01(down - s));
                Paint(&p, white, 0.10f * Blurred(d, 3.0f));
            }
            if (!(y & 1))
                Paint(&p, black, 0.04f);
            if (y < 11)
            {
                Paint(&p, Mixf(stripTop, stripLow, Clamp01(v / 11)), Clamp01(10.25f - y));
                Paint(&p, mint, 0.9f * Clamp01(Minf(y + 1, 10.5f) - Maxf(y, 9.5f)));
            }
            if (dock && y >= DOCK_Y - 8)
            {
                float d = fabsf(v - DOCK_Y) - 0.75f;
                bool8 in = y >= DOCK_Y;

                if (in)
                    Paint(&p, Mixf(stripLow, dockLow, (v - DOCK_Y) / (H - DOCK_Y)), 1.0f);
                Paint(&p, mint, 0.35f * (Blurred(v - DOCK_Y - 0.75f, 1.5f) - Blurred(v - DOCK_Y + 0.75f, 1.5f)));
                Paint(&p, mint, Cover(d));
                if (in && !(y & 1))
                    Paint(&p, black, 0.06f);
            }
            dst[x * rows + (H - 1 - y)] = PackPx(&p);
        }
}

/* ---------------------------------------------------------------- battle */

/* The engraved Poké Ball, the band running out to the sides with a step. */
static float BattleBall(float u, float v)
{
    const float R = 104;
    float d = sqrtf(u * u + v * v), a = fabsf(u);
    float s = Minf(Cover(d - (R + 9)), 1.0f - Cover(d - R));
    /* The side bands: 8 lower past 34 of the ball's edge, their upper line
     * bent from 26, their lower one from 30. */
    float top = -7 + 8 * Clamp01((a - (R + 26)) / 8), low = 7 + 8 * Clamp01((a - (R + 30)) / 8);

    if (a > R + 4)
        s = Maxf(s, Clamp01(v + 0.5f - top) * Clamp01(low - v + 0.5f));
    else if (a >= 34 && a <= R)
        s = Maxf(s, Cover(fabsf(v) - 7));
    s = Maxf(s, Cover(d - 36));
    s = Minf(s, 1.0f - Cover(d - 26));
    return Maxf(s, Cover(d - 15));
}

/* The dark bar's edge at column u: 11 rows deep at the sides, 7 between. */
static float BarEdge(float u, float side, float at, float mid, float to)
{
    float x = u < W - u ? u : W - u;

    return side + (mid - side) * Clamp01((x - at) / (to - at));
}

static void DrawBattleBackdrop(u16 *dst)
{
    static const float gradT[3] = {0, 0.45f, 1};
    static const Rgbf grad[3] = {{58, 156, 134}, {70, 174, 148}, {44, 128, 112}};
    static const Rgbf white = {255, 255, 255}, black = {0, 0, 0}, vignette = {22, 70, 64}, dots = {34, 108, 94},
                      upper = {30, 100, 88}, lower = {130, 220, 192}, lineTop = {44, 130, 112}, lineLow = {34, 108, 94},
                      ringHi = {104, 196, 170}, ringLo = {30, 96, 84}, button = {92, 186, 160}, ring = {40, 120, 104},
                      bar = {18, 44, 52}, bar2 = {30, 66, 74}, mint = {156, 226, 206};
    const float cx = W / 2, cy = 124 + CTR_BOTTOM_EXTRA / 2, R = 104;

    for (int x = 0; x < W; ++x)
        for (int y = 0; y < H; ++y)
        {
            float u = x + 0.5f, v = y + 0.5f, bu = u - cx, bv = v - cy, d = sqrtf(bu * bu + bv * bv);
            float s = BattleBall(bu, bv), up = BattleBall(bu, bv - 1), down = BattleBall(bu, bv + 1);
            Rgbf base = Ramp(gradT, grad, 3, v / H);
            Px p = {0, base.r, base.g, base.b};

            Paint(&p, vignette, 0.55f * Vignette(u, v));
            /* The halftone toward the sides: dots 4 apart, every other row half a step along. */
            if (x < 50 || x >= W - 50)
            {
                int gy = 14 + 4 * (int)floorf((v - 12) / 4), shift = (gy / 4) & 1 ? 2 : 0;
                float gx = 4 * floorf((u - shift + 2) / 4), e = Minf(gx, W - gx) / 46;

                if (gy >= 14 && gy < H - 14 && e < 1)
                {
                    float du = u - (gx + shift), dv = v - gy;

                    Paint(&p, dots, 0.55f * Cover(sqrtf(du * du + dv * dv) - (1 - e) * 1.5f));
                }
            }
            Paint(&p, bv < 0 ? upper : lower, (bv < 0 ? 0.30f : 0.16f) * Cover(d - R));
            Paint(&p, Mixf(lineTop, lineLow, v / H), s);
            Paint(&p, ringHi, 0.8f * Clamp01(up - s));
            Paint(&p, ringLo, 0.7f * Clamp01(down - s));
            Paint(&p, button, 0.9f * Cover(d - 12));
            if (d < 24)
                Paint(&p, white, 0.35f * Blurred((sqrtf((bu + 2) * (bu + 2) / 36 + (bv + 6) * (bv + 6) / 16) - 1) * 4.8f, 2.0f));
            Paint(&p, ring, 0.45f * Minf(Cover(d - 74), 1.0f - Cover(d - 72)));
            if (!(y & 1))
                Paint(&p, black, 0.05f);
            /* The dark bars, notched, edged with a mint line: the foot's as the top's. */
            if (y < 18 || y >= H - 18)
            {
                float r = v < H * 0.5f ? v : H - v, edge = (r - BarEdge(u, 11, 48, 7, 56)) * 0.95f;
                float fine = (r - BarEdge(u, 3, 52, 1, 58)) * 0.95f;

                Paint(&p, Mixf(bar, bar2, Clamp01(r / 12)), Cover(edge));
                Paint(&p, mint, 0.35f * (Blurred(edge - 0.75f, 1.5f) - Blurred(edge + 0.75f, 1.5f)));
                Paint(&p, mint, Cover(fabsf(edge) - 0.75f));
                Paint(&p, mint, 0.35f * Clamp01(Minf(fine + 0.5f, 0.25f) - Maxf(fine - 0.5f, -0.25f)));
            }
            dst[x * H + (H - 1 - y)] = PackPx(&p);
        }
}
