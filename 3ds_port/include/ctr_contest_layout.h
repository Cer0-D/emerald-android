#ifndef CTR_CONTEST_LAYOUT_H
#define CTR_CONTEST_LAYOUT_H

/*
 * The contest hall on the 3DS (3ds_port only).
 *
 * The top screen shows the stage alone, the GBA picture's x 0..200 and
 * y 0..120 doubled (CTR_CONTEST_ZOOM), with the text box drawn 1:1 along its
 * bottom (3ds_video.c, the contest's present). The contestants' boxes and the
 * curtain that drops over them - the GBA's right-hand column, x 144..240 - are
 * drawn on the bottom screen instead (3ds_bottom_contest.inc), from the
 * game's own state (3ds_contest_view.inc); on the top screen that column's
 * layers are left out of the picture.
 *
 * Within the doubled view the judge stands a little left of the GBA's place
 * and the Pokemon appealing well right of it, so the two do not stand in one
 * column of a picture that is no longer cut off at x 144. Both move in the
 * game's own coordinates (contest.c; battle_anim_mons.c for the appealing
 * Pokemon), so the move animations aimed at them follow.
 *
 * In GBA pixels.
 *
 * A single screen (CtrVideo_SingleScreen, never a 3DS) has no bottom one for
 * the boxes and the moves: its contest is the GBA's own picture, whole, and
 * nothing in it is moved (CtrContest_GbaPicture). With its new menus it is the
 * stage too, the boxes over its right side (3ds_bottom_contestwin.inc): the
 * judge goes further left, out from under them, and the Pokemon stays at the
 * GBA's place.
 */
int CtrVideo_SingleScreen(void);
int CtrContest_GbaPicture(void);
#define CTR_CONTEST_VIEW_W 200
#define CTR_CONTEST_VIEW_H 120
#define CTR_CONTEST_ZOOM 2
/* The column of the contestants' boxes and of the curtain. */
#define CTR_CONTEST_BOXES_X 144
/* The judge and the spotlight under it (BG3's tiles, moved by whole tiles). */
#define CTR_CONTEST_JUDGE_DX (CtrContest_GbaPicture() ? 0 : CtrVideo_SingleScreen() ? -48 : -24)
/* The Pokemon appealing: right of the judge, and lifted by the 16 rows the
 * text box drawn 1:1 covers more than the GBA's does (it starts at the view's
 * line 96, the GBA's at 112), so as much of it shows as on the GBA. */
#define CTR_CONTEST_MON_DX (CtrVideo_SingleScreen() ? 0 : 40)
#define CTR_CONTEST_MON_RISE (CtrContest_GbaPicture() ? 0 : 16)
/* How far right it starts sliding in from: just past the view's edge (the
 * GBA's 120 on a single screen). */
#define CTR_CONTEST_MON_SLIDE_IN \
    (CtrVideo_SingleScreen() ? 120 : CTR_CONTEST_VIEW_W - (112 + CTR_CONTEST_MON_DX) + 32)

#endif
