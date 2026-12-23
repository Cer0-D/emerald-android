package com.cer0.emerald;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.view.HapticFeedbackConstants;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.DisplayCutout;
import android.view.WindowInsets;

/*
 * The GBA's buttons drawn over the top screen, for a device without a
 * controller (MainActivity shows them while no gamepad is connected): the
 * d-pad on the left, A and B on the right, L and R in the top corners,
 * Select and Start in the bottom ones. Every finger is followed: sliding
 * from one button onto another moves the press; the d-pad gives one of four
 * directions, no diagonals. Presses go to the game as the keys of a controller
 * (MainActivity.nativeKey), so they behave exactly like one.
 *
 * Drawn from the pixel art in res/drawable-nodpi/touch_controls.png, one
 * sheet holding every button idle and pressed, at a whole-number scale with
 * no smoothing (every art pixel the same size and sharp), 75% opaque; 30%
 * the ones over the single screen's start menu, for it to be read under them.
 */
final class TouchControls extends View {
    private static final int UP = 0, DOWN = 1, LEFT = 2, RIGHT = 3, A = 4, B = 5, L = 6, R = 7,
            START = 8, SELECT = 9, COUNT = 10;
    private static final int[] KEYS = {
        KeyEvent.KEYCODE_DPAD_UP, KeyEvent.KEYCODE_DPAD_DOWN, KeyEvent.KEYCODE_DPAD_LEFT,
        KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_B,
        KeyEvent.KEYCODE_BUTTON_L1, KeyEvent.KEYCODE_BUTTON_R1, KeyEvent.KEYCODE_BUTTON_START,
        KeyEvent.KEYCODE_BUTTON_SELECT,
    };

    /* The sheet's cells, in art pixels: x, y, width, height. A button's idle
     * and pressed cells line up, so the pressed one sinks in place. The
     * d-pad has one picture per direction held (+ is Start, - is Select). */
    private static final int[][] PAD_CELLS = {
        {0, 0, 32, 34}, {64, 0, 32, 34}, {32, 0, 32, 34}, {128, 0, 32, 34}, {96, 0, 32, 34},
    }; // idle, then up, down, left, right held
    private static final int[][] IDLE_CELLS = new int[COUNT][], DOWN_CELLS = new int[COUNT][];
    static {
        IDLE_CELLS[R] = new int[] {0, 34, 32, 16};   DOWN_CELLS[R] = new int[] {32, 34, 32, 16};
        IDLE_CELLS[L] = new int[] {64, 34, 32, 16};  DOWN_CELLS[L] = new int[] {96, 34, 32, 16};
        IDLE_CELLS[A] = new int[] {128, 34, 16, 18}; DOWN_CELLS[A] = new int[] {144, 34, 16, 18};
        IDLE_CELLS[B] = new int[] {0, 50, 16, 18};   DOWN_CELLS[B] = new int[] {16, 50, 16, 18};
        IDLE_CELLS[START] = new int[] {32, 50, 15, 7};  DOWN_CELLS[START] = new int[] {47, 50, 15, 7};
        IDLE_CELLS[SELECT] = new int[] {32, 57, 15, 7}; DOWN_CELLS[SELECT] = new int[] {47, 57, 15, 7};
    }

    /* Laid out in onSizeChanged: the d-pad's centre and radius, the round
     * buttons' centres and radius, the bars' rectangles. */
    private float mPadX, mPadY, mPadR;
    private final float[] mRoundX = new float[COUNT], mRoundY = new float[COUNT];
    private float mRoundR;
    private final RectF[] mBar = new RectF[COUNT];
    private final boolean[] mDown = new boolean[COUNT];
    /* Screen pixels per art pixel, a whole number. */
    private int mScale = 1;
    private final Bitmap mSheet;
    private final Paint mArt = new Paint();
    private final Rect mSrc = new Rect();
    private final RectF mDst = new RectF();

    TouchControls(Context c) {
        super(c);
        // No R class in this build: the sheet by name, in the resources'
        // own package (the dev build renames only the manifest's).
        String pkg = c.getResources().getResourcePackageName(c.getApplicationInfo().icon);
        int id = c.getResources().getIdentifier("touch_controls", "drawable", pkg);
        BitmapFactory.Options o = new BitmapFactory.Options();
        o.inScaled = false;
        mSheet = BitmapFactory.decodeResource(c.getResources(), id, o);
        mArt.setFilterBitmap(false);
        sControls = this;
    }

    private static final int ALPHA = 191, ALPHA_OVER_MENU = 77;

    /* Where the start menu is, called by the game's thread as it opens and
     * closes (android_main.c): its plates and the one in the opposite corner
     * (the Safari Balls left), each left, top, right and bottom as parts of
     * the view; empty when there is none. */
    private static volatile float[] sMenu = new float[8];
    private static volatile TouchControls sControls;

    static void menuPlaced(float l, float t, float r, float b, float l2, float t2, float r2, float b2) {
        sMenu = new float[] {l, t, r, b, l2, t2, r2, b2};
        TouchControls c = sControls;
        if (c != null) c.postInvalidate();
    }

    private boolean overMenu(RectF r) {
        float[] m = sMenu;
        float w = getWidth(), h = getHeight();
        for (int i = 0; i < 8; i += 4)
            if (r.left < m[i + 2] * w && r.right > m[i] * w && r.top < m[i + 3] * h && r.bottom > m[i + 1] * h)
                return true;
        return false;
    }

    /* Kept clear on both sides: a camera hole or notch on either edge (the
     * larger of the two safe insets, so the layout stays symmetric), and
     * the same at the top and bottom. Follows the phone being turned over. */
    private int mSafeX, mSafeY;

    @Override public WindowInsets onApplyWindowInsets(WindowInsets insets) {
        DisplayCutout cut = insets.getDisplayCutout();
        int x = cut == null ? 0 : Math.max(cut.getSafeInsetLeft(), cut.getSafeInsetRight());
        int y = cut == null ? 0 : Math.max(cut.getSafeInsetTop(), cut.getSafeInsetBottom());
        if (x != mSafeX || y != mSafeY) {
            mSafeX = x;
            mSafeY = y;
            layout(getWidth(), getHeight());
            invalidate();
        }
        return super.onApplyWindowInsets(insets);
    }

    @Override protected void onSizeChanged(int w, int h, int ow, int oh) { layout(w, h); }

    private void layout(int fullW, int fullH) {
        if (fullW <= 0 || fullH <= 0) return;
        // The buttons are laid out in the safe area, offset into place below.
        int w = fullW - 2 * mSafeX, h = fullH - 2 * mSafeY;
        // Sized by the screen's height, the hand's reach in landscape: the
        // d-pad (32 art pixels wide) about a third of it.
        float m = h * 0.07f;
        mScale = Math.max(1, Math.round(h * 0.34f / 32));
        int k = mScale;
        mPadR = 16 * k;
        mPadX = m + mPadR;
        mPadY = h * 0.58f;
        mRoundR = 8 * k;
        mRoundX[A] = w - m - mRoundR;
        mRoundY[A] = mPadY - mRoundR * 0.7f;
        mRoundX[B] = mRoundX[A] - mRoundR * 2.4f;
        mRoundY[B] = mPadY + mRoundR * 0.7f;
        float bw = 32 * k, bh = 16 * k, top = h * 0.04f;
        mBar[L] = new RectF(m * 0.6f, top, m * 0.6f + bw, top + bh);
        mBar[R] = new RectF(w - m * 0.6f - bw, top, w - m * 0.6f, top + bh);
        float sw = 15 * k, sh = 7 * k, bottom = h - h * 0.05f;
        // Select and Start mirror each other, a third of the way in from
        // under the d-pad towards the middle.
        float selX = mPadX + (w / 2f - mPadX) * 0.3f, startX = w - selX;
        mBar[SELECT] = new RectF(selX - sw / 2, bottom - sh, selX + sw / 2, bottom);
        mBar[START] = new RectF(startX - sw / 2, bottom - sh, startX + sw / 2, bottom);
        mPadX += mSafeX;
        mPadY += mSafeY;
        for (int b = 0; b < COUNT; b++) {
            mRoundX[b] += mSafeX;
            mRoundY[b] += mSafeY;
            if (mBar[b] != null) mBar[b].offset(mSafeX, mSafeY);
        }
    }

    /* The buttons a finger at (x, y) presses, as bits. Touch areas reach a
     * little past what is drawn, so a thumb slightly off still lands. */
    private int hit(float x, float y) {
        float dx = x - mPadX, dy = y - mPadY, d = (float) Math.hypot(dx, dy);
        if (d <= mPadR * 1.35f) {
            if (d < mPadR * 0.2f) return 0;
            // Four directions, no diagonals: the one nearest the finger.
            if (Math.abs(dx) >= Math.abs(dy)) return 1 << (dx > 0 ? RIGHT : LEFT);
            return 1 << (dy > 0 ? DOWN : UP);
        }
        for (int b : new int[] {A, B})
            if (Math.hypot(x - mRoundX[b], y - mRoundY[b]) <= mRoundR * 1.3f) return 1 << b;
        for (int b : new int[] {L, R, START, SELECT}) {
            RectF r = mBar[b];
            float gx = r.height() * 0.4f, gy = r.height() * 0.5f;
            if (x >= r.left - gx && x <= r.right + gx && y >= r.top - gy && y <= r.bottom + gy) return 1 << b;
        }
        return 0;
    }

    /* The finger that went down on no button: the top screen's touch (the
     * bottom screen's window on a single screen), followed until let go. */
    private int mFree = -1;

    @Override public boolean onTouchEvent(MotionEvent e) {
        int action = e.getActionMasked(), lifted = -1;
        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP)
            lifted = e.getActionIndex();
        if ((action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) && mFree < 0) {
            int i = e.getActionIndex();
            if (hit(e.getX(i), e.getY(i)) == 0) {
                mFree = e.getPointerId(i);
                MainActivity.nativeTouchTop(0, e.getX(i), e.getY(i), getWidth(), getHeight());
            }
        }
        int held = 0;
        if (action != MotionEvent.ACTION_CANCEL)
            for (int i = 0; i < e.getPointerCount(); i++)
                if (i != lifted && e.getPointerId(i) != mFree) held |= hit(e.getX(i), e.getY(i));
        if (mFree >= 0) {
            int i = e.findPointerIndex(mFree);
            boolean up = action == MotionEvent.ACTION_CANCEL || i < 0 || i == lifted;
            if (up) {
                float x = i >= 0 ? e.getX(i) : 0, y = i >= 0 ? e.getY(i) : 0;
                MainActivity.nativeTouchTop(action == MotionEvent.ACTION_CANCEL ? 3 : 1, x, y, getWidth(), getHeight());
                mFree = -1;
            } else if (action == MotionEvent.ACTION_MOVE) {
                MainActivity.nativeTouchTop(2, e.getX(i), e.getY(i), getWidth(), getHeight());
            }
        }
        apply(held);
        return true;
    }

    /* Hand the game every change: releases, then presses. */
    private void apply(int held) {
        boolean pressed = false, changed = false;
        for (int b = 0; b < COUNT; b++) {
            boolean now = (held >> b & 1) != 0;
            if (now == mDown[b] || now) continue;
            mDown[b] = false;
            MainActivity.nativeKey(KEYS[b], false);
            changed = true;
        }
        for (int b = 0; b < COUNT; b++) {
            boolean now = (held >> b & 1) != 0;
            if (!now || mDown[b]) continue;
            mDown[b] = true;
            MainActivity.nativeKey(KEYS[b], true);
            changed = pressed = true;
        }
        if (pressed) performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
        if (changed) invalidate();
    }

    /* Hidden or the app leaving: nothing may stay held. */
    void releaseAll() { apply(0); }

    /* One cell of the sheet, scaled, its centre at (cx, cy). */
    private void art(Canvas c, int[] cell, float cx, float cy) {
        float w = cell[2] * mScale, h = cell[3] * mScale;
        // Whole screen pixels, so no art pixel comes out a pixel wider.
        float x = Math.round(cx - w / 2), y = Math.round(cy - h / 2);
        mSrc.set(cell[0], cell[1], cell[0] + cell[2], cell[1] + cell[3]);
        mDst.set(x, y, x + w, y + h);
        mArt.setAlpha(overMenu(mDst) ? ALPHA_OVER_MENU : ALPHA);
        c.drawBitmap(mSheet, mSrc, mDst, mArt);
    }

    @Override protected void onDraw(Canvas c) {
        if (mSheet == null) return;
        int pad = 0;
        for (int d : new int[] {UP, DOWN, LEFT, RIGHT})
            if (mDown[d]) { pad = 1 + d; break; }
        art(c, PAD_CELLS[pad], mPadX, mPadY);
        for (int b : new int[] {A, B})
            art(c, (mDown[b] ? DOWN_CELLS : IDLE_CELLS)[b], mRoundX[b], mRoundY[b]);
        for (int b : new int[] {L, R, START, SELECT})
            art(c, (mDown[b] ? DOWN_CELLS : IDLE_CELLS)[b], mBar[b].centerX(), mBar[b].centerY());
    }
}
