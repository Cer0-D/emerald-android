/*
 * The top panel (3ds_top_panel.h) on Android: the picture the bottom screen's
 * code draws for the top screen (the Battle Factory's rentals, the title's
 * top), shown in place of the game's while it is asked for. The state is
 * 3ds_top_panel.c's; instead of a texture drawn by citro2d, the video
 * (android_video.c) has it painted into its top picture, centred on the
 * wider screen.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "3ds_top_panel.h"

#define PW CTR_TOP_PANEL_W
#define PH CTR_TOP_PANEL_H
/* Frames the panel stays without a Keep: the bottom screen asks every frame. */
#define KEEP_FRAMES 3

/* Columns of CTR_TOP_PANEL_STRIDE: the bottom canvas helpers paint it. */
#define STRIDE CTR_TOP_PANEL_STRIDE
static uint16_t sPicture[PW * CTR_TOP_PANEL_STRIDE_MAX];
static bool sHas, sWhite;
static unsigned sKeep, sDark;

uint16_t *CtrTopPanel_Canvas(void) { return sPicture; }

void CtrTopPanel_Show(void)
{
    sHas = true;
    sKeep = KEEP_FRAMES;
    sDark = 0;
    sWhite = false;
}

void CtrTopPanel_Keep(unsigned dark)
{
    if (!sHas)
        return;
    sKeep = KEEP_FRAMES;
    sDark = dark > 16 ? 16 : dark;
    sWhite = false;
}

void CtrTopPanel_KeepWhite(unsigned light)
{
    if (!sHas)
        return;
    sKeep = KEEP_FRAMES;
    sDark = light > 16 ? 16 : light;
    sWhite = true;
}

bool CtrTopPanel_Active(void) { return sHas && sKeep != 0; }

void CtrTopPanel_Tick(void)
{
    if (sKeep != 0 && --sKeep == 0)
        sHas = false;
}

/* The 3DS's video side: here AndroidTopPanel_Paint does it all. */
void CtrTopPanel_Upload(void) {}
void CtrTopPanel_Draw(void) {}
void CtrTopPanel_Idle(void) {}

/* RGB565 to the top picture's RGBA bytes, faded towards black or white. */
static uint32_t Pixel(uint16_t c)
{
    unsigned r = ((c >> 11) & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;

    if (sDark != 0)
    {
        unsigned to = sWhite ? 255 : 0;

        r = (r * (16 - sDark) + to * sDark) / 16;
        g = (g * (16 - sDark) + to * sDark) / 16;
        b = (b * (16 - sDark) + to * sDark) / 16;
    }
    return 0xFF000000u | (b << 16) | (g << 8) | r;
}

/* Over `out` (width x height, RGBA rows): the panel, centred, plain bars of
 * the fade's colour beside it on a wider screen (its edges carried out
 * streaked). The canvas is the bottom canvas' layout: column by column,
 * each from the bottom row up, the panel's rows the last of each. */
void AndroidTopPanel_Paint(uint32_t *out, int width, int height)
{
    int left = (width - PW) / 2, top = (height - PH) / 2;
    uint32_t bar = Pixel(0);

    for (int y = 0; y < height; ++y)
    {
        int py = y - top;
        uint32_t *row = out + (size_t)y * (size_t)width;

        for (int x = 0; x < width; ++x)
        {
            int px = x - left;

            row[x] = px < 0 || px >= PW || py < 0 || py >= PH ? bar : Pixel(sPicture[px * STRIDE + (STRIDE - 1 - py)]);
        }
    }
}
