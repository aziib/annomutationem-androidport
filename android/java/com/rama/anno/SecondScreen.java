package com.rama.anno;

import android.app.Presentation;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Display;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;

/** Big buttons on a second display (the lower screen of a Retroid Pocket Duo): the buttons a handheld is short of, and the frame rate. */
final class SecondScreen extends Presentation {
    /** The display next to the one the game is on, or null when the device has only one. */
    static Display find(Context c, Display game) {
        DisplayManager m = (DisplayManager) c.getSystemService(Context.DISPLAY_SERVICE);
        int own = game == null ? Display.DEFAULT_DISPLAY : game.getDisplayId();
        for (Display d : m.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION)) if (d.getDisplayId() != own) return d;
        for (Display d : m.getDisplays()) if (d.getDisplayId() != own && (d.getFlags() & Display.FLAG_PRIVATE) == 0) return d;
        return null;
    }
    private final Panel panel;
    SecondScreen(Context c, Display d) { super(c, d); panel = new Panel(getContext()); }
    @Override protected void onCreate(Bundle b) { super.onCreate(b); setup(getWindow(), panel); setContentView(panel); setCancelable(false); }
    static void setup(android.view.Window w, Panel panel) {
        // The gamepad must keep talking to the game, so this window never takes the input focus; touches still arrive
        w.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON | WindowManager.LayoutParams.FLAG_FULLSCREEN);
        w.getAttributes().layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        panel.setSystemUiVisibility(View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
            | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
    }
    @Override protected void onStart() { super.onStart(); panel.start(); }
    @Override protected void onStop() { panel.stop(); super.onStop(); }

    static final class Panel extends View {
        private static final String[] NAME = {"Menu", "Map / Select", "L3", "R3", "LT", "RT", "LB", "RB"};
        private static final int[] KEY = {Glyph.START, Glyph.SELECT, Glyph.L3, Glyph.R3, Glyph.L2, Glyph.R2, Glyph.L1, Glyph.R1};
        private final Handler ui = new Handler(Looper.getMainLooper());
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG), t = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final RectF[] box = new RectF[KEY.length];
        private final int[] finger = new int[KEY.length];
        private boolean running;
        private String fps = "";

        Panel(Context c) {
            super(c); setBackgroundColor(0xff07090f);
            t.setTypeface(Typeface.create("sans-serif-medium", Typeface.BOLD)); t.setTextAlign(Paint.Align.CENTER);
            for (int i = 0; i < box.length; i++) { box[i] = new RectF(); finger[i] = -1; }
        }
        void start() { if (running) return; running = true; ui.post(tick); }
        void stop() {
            if (!running) return;
            running = false; ui.removeCallbacksAndMessages(null);
            for (int i = 0; i < KEY.length; i++) set(i, -1);
        }
        private final Runnable tick = new Runnable() {
            @Override public void run() {
                if (!running) return;
                String f = String.format(java.util.Locale.US, "%.1f fps", GameActivity.nativeFps());
                if (!f.equals(fps)) { fps = f; invalidate(); }
                ui.postDelayed(this, 500);
            }
        };
        @Override protected void onSizeChanged(int w, int h, int ow, int oh) {
            float top = h * 0.14f, gap = Math.min(w, h) * 0.03f, cw = (w - gap * 3) / 2, ch = (h - top - gap * 5) / 4;
            for (int i = 0; i < box.length; i++) {
                float x = gap + (i % 2) * (cw + gap), y = top + gap + (i / 2) * (ch + gap);
                box[i].set(x, y, x + cw, y + ch);
            }
        }
        @Override protected void onDraw(Canvas c) {
            float h = getHeight();
            t.setColor(0xff8fa3c0); t.setTextSize(h * 0.06f); c.drawText(fps, getWidth() / 2f, h * 0.09f, t);
            for (int i = 0; i < box.length; i++) {
                p.setStyle(Paint.Style.FILL); p.setColor(finger[i] >= 0 ? 0xff3a5a8c : 0xff18202e);
                float r = box[i].height() * 0.22f;
                c.drawRoundRect(box[i], r, r, p);
                t.setColor(0xffe8eef8); t.setTextSize(box[i].height() * 0.3f);
                c.drawText(NAME[i], box[i].centerX(), box[i].centerY() + t.getTextSize() * 0.35f, t);
            }
        }
        private void set(int i, int id) {
            boolean was = finger[i] >= 0, now = id >= 0;
            finger[i] = id;
            if (was != now) { GameActivity g = GameActivity.current; if (g != null) g.tab(KEY[i], now); invalidate(); }
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            int a = e.getActionMasked(), k = e.getActionIndex();
            if (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_POINTER_DOWN) {
                for (int i = 0; i < box.length; i++) if (box[i].contains(e.getX(k), e.getY(k))) set(i, e.getPointerId(k));
            } else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_POINTER_UP) {
                int id = e.getPointerId(k);
                for (int i = 0; i < box.length; i++) if (finger[i] == id) set(i, -1);
                if (a == MotionEvent.ACTION_UP) performClick();
            } else if (a == MotionEvent.ACTION_CANCEL) for (int i = 0; i < box.length; i++) set(i, -1);
            return true;
        }
        @Override public boolean performClick() { return super.performClick(); }
    }
}
