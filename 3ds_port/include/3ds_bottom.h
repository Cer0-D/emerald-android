#ifndef CTR_BOTTOM_H
#define CTR_BOTTOM_H

#include <stdbool.h>
#include <stdint.h>

/*
 * The bottom screen: a touch companion to the game on the top screen (party,
 * region map, bag and trainer card in the field; action and move buttons in
 * battle). See docs/ARCHITECTURE.md.
 *
 * It is drawn by the CPU into a 320x240 canvas laid out exactly like the
 * bottom framebuffer (RGB565, column-major, each column bottom-to-top), and
 * only when what it shows changes. There is no GPU pass, no texture and no
 * VRAM: on an Old 3DS the compositor and the voxel overworld need all of it.
 */
#ifdef PLATFORM_ANDROID
/*
 * As large as the second display's shape asks for (CtrBottom_SizeFor): never
 * less than the 3DS's 320x240, wider or taller than it, so a pixel is square
 * on any screen. 320x280 on the Ayn Thor's 1240x1080, 320x240 on a 4:3
 * display, 428x240 on a 16:9 one. A display past the largest canvas (_MAX)
 * has black bars. It changes between frames, with the display
 * (CtrBottom_SetSize); a single screen's menu window is laid out on 320x280.
 */
extern int gCtrBottomW, gCtrBottomH;
#define CTR_BOTTOM_WIDTH gCtrBottomW
#define CTR_BOTTOM_HEIGHT gCtrBottomH
#define CTR_BOTTOM_WIDTH_MAX 560
#define CTR_BOTTOM_HEIGHT_MAX 400
#define CTR_BOTTOM_WIDTH_START 320
#define CTR_BOTTOM_HEIGHT_START 280
/* The canvas for a display of w x h pixels. */
void CtrBottom_SizeFor(int w, int h, int *canvasW, int *canvasH);
/* On the game's thread, between frames. */
void CtrBottom_SetSize(int w, int h);
#else
#define CTR_BOTTOM_WIDTH 320
#define CTR_BOTTOM_HEIGHT 240
#define CTR_BOTTOM_WIDTH_MAX CTR_BOTTOM_WIDTH
#define CTR_BOTTOM_HEIGHT_MAX CTR_BOTTOM_HEIGHT
#define CTR_BOTTOM_WIDTH_START CTR_BOTTOM_WIDTH
#define CTR_BOTTOM_HEIGHT_START CTR_BOTTOM_HEIGHT
#endif
/* Columns and rows over the 3DS's 320x240: the views spread over them, those
 * that keep to 240 rows centred. */
#define CTR_BOTTOM_WIDE (CTR_BOTTOM_WIDTH - 320)
#define CTR_BOTTOM_EXTRA (CTR_BOTTOM_HEIGHT - 240)

/* Native side (libctru): copy columns [x0, x1) of the canvas to the screen. */
void CtrBottom_Blit(const uint16_t *canvas, int x0, int x1);
/* Same, restricted to rows [y0, y1) of those columns. */
void CtrBottom_BlitRect(const uint16_t *canvas, int x0, int y0, int x1, int y1);
/* What the last Blit or BlitRect spent copying to the screen and flushing the
 * data cache, in system ticks (0 if nothing was sent): the slow-redraw log. */
void CtrBottom_LastBlitTicks(uint64_t *copy, uint64_t *flush);
/* The whole canvas at level/4 of its brightness (0..4), for fades. */
void CtrBottom_BlitDim(const uint16_t *canvas, int level);

/* Game side. Init before AgbMain; Frame once per frame, after input is
 * scanned and before the game reads its keys. */
void CtrBottom_Init(void);
void CtrBottom_Frame(void);
/* The game's soft reset: forget the game it was in (back to the title's
 * screen, no menu session, plan or focus) and let the top screen go. */
void CtrBottom_SoftReset(void);
/* Back from HOME or sleep (the APT hook): a touch held across it is let go
 * and the screen drawn again, on the next Frame. */
void CtrBottom_OnResume(void);
/* Keys the bottom screen presses on the player's behalf this frame. */
uint16_t CtrBottom_InjectedKeys(void);
/* The player's keys as the game should see them: none while the button
 * column has the X focus, or until the keys that left it are let go. */
uint16_t CtrBottom_FilterKeys(uint16_t held);
/* A single-screen device (CtrVideo_SingleScreen): whether the bottom screen
 * is to be shown, as a window over the top one - while START (X's part
 * there) has given it the buttons, or a game screen runs in it. */
bool CtrBottom_PanelShown(void);
/* On a single screen, the game's screens that stay on the top one as on the
 * GBA instead of going to the bottom screen: the PC's boxes and what they
 * open, and battles with their menus, bag and party (the last two in the menu
 * window instead with NEW SINGLE-SCREEN MENUS: BattleWindows). */
bool CtrBottom_Vanilla(void);
/* A single screen with those menus, out of battle: the shop, a trade, a
 * letter, and the bag and party the game opens have the menu window too
 * (bool8 to the game). */
unsigned char CtrBottom_GameWindows(void);
#ifdef CTR_TEST_SWOOP
void CtrBottom_TestSwoop(unsigned step);
#endif

#endif
