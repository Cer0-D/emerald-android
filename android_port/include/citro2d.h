/*
 * The part of citro2d that the 3DS backend's own drawings use (the Pokédex
 * device on the top screen, 3ds_dex_top.c; the Fly cinematic's cloud and
 * sky, android_fly.c), over GLES 3 (android_c2d.c): solid and shaded
 * rectangles, triangles, lines, circles, tinted and turned images through
 * the view matrix, the shim's scissor. Drawn into the target AndroidC2D_Begin names, in the
 * top screen's picture coordinates (CTR_GAME_WIDTH x CTR_GAME_HEIGHT, from
 * the top left), batched until C2D_Flush or AndroidC2D_End.
 */
#ifndef ANDROID_CITRO2D_H
#define ANDROID_CITRO2D_H

#include <stdbool.h>
#include "citro3d.h"

typedef struct
{
    u16 width, height;
    float left, top, right, bottom;   /* top 1 is the texture's first row, as on the 3DS */
} Tex3DS_SubTexture;

typedef struct
{
    C3D_Tex *tex;
    const Tex3DS_SubTexture *subtex;
} C2D_Image;

typedef struct
{
    u32 color;
    float blend;
} C2D_Tint;
typedef struct
{
    C2D_Tint corners[4];
} C2D_ImageTint;

typedef enum
{
    C2D_TopLeft, C2D_TopRight, C2D_BotLeft, C2D_BotRight,
} C2D_Corner;

/* A tint's corner: its colour's alpha multiplies the texture's, and `blend`
 * of the way from the texture's colour to the tint's (citro2d's own). */
static inline void C2D_SetImageTint(C2D_ImageTint *tint, C2D_Corner corner, u32 color, float blend)
{
    tint->corners[corner].color = color;
    tint->corners[corner].blend = blend;
}
static inline void C2D_PlainImageTint(C2D_ImageTint *tint, u32 color, float blend)
{
    for (unsigned i = 0; i < 4; ++i)
        C2D_SetImageTint(tint, (C2D_Corner)i, color, blend);
}

bool C2D_DrawRectangle(float x, float y, float depth, float w, float h, u32 clr0, u32 clr1, u32 clr2, u32 clr3);
static inline bool C2D_DrawRectSolid(float x, float y, float depth, float w, float h, u32 clr)
{
    return C2D_DrawRectangle(x, y, depth, w, h, clr, clr, clr, clr);
}
bool C2D_DrawTriangle(float x0, float y0, u32 clr0, float x1, float y1, u32 clr1, float x2, float y2, u32 clr2,
                      float depth);
bool C2D_DrawImageAt(C2D_Image img, float x, float y, float depth, const C2D_ImageTint *tint, float scaleX,
                     float scaleY);
/* Centred on (x, y), turned by `angle` radians about its centre. */
bool C2D_DrawImageAtRotated(C2D_Image img, float x, float y, float depth, float angle, const C2D_ImageTint *tint,
                            float scaleX, float scaleY);
bool C2D_DrawLine(float x0, float y0, u32 clr0, float x1, float y1, u32 clr1, float thickness, float depth);
bool C2D_DrawCircleSolid(float x, float y, float depth, float radius, u32 clr);
void C2D_Flush(void);
void C2D_ViewReset(void);
void C2D_ViewSave(C3D_Mtx *matrix);
void C2D_ViewRestore(const C3D_Mtx *matrix);

/* Android: draw into `fbo`, a w x h picture `scale` times as many pixels
 * across, until End; straight alpha over what is there. */
void AndroidC2D_Begin(unsigned fbo, int w, int h, float scale);
void AndroidC2D_End(void);

#endif
