package com.rama.anno;

import android.app.Activity;
import android.view.Gravity;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;

/**
 * The Cheats page of the start screen and of the Back menu. The start screen keeps its choices in the settings, and the game starts
 * with them; changes in the Back menu count until the game is closed. The numbers are those of runtime/cheat.cpp.
 */
final class Cheats {
    private static final int ON = 0, MULT = 1, SPEED = 2, DEFENSE = 3, ITEM = -1;
    static native void nativeSet(int id, int value);
    private static native int nativeGet(int id);

    private final Activity a;
    private final LinearLayout l;
    private final Settings set;  // null in the running game
    private Cheats(Activity a, LinearLayout l, Settings set) { this.a = a; this.l = l; this.set = set; }

    private static final int SWITCHES = 3;
    private static final int PERCENT = 1 << 2;
    private static int off(int id) { return (PERCENT >> id & 1) != 0 ? 100 : 0; }
    private static int chosen(Settings s, int id) {
        try { return Integer.parseInt(s.get("cheat." + id, "" + off(id))); } catch (NumberFormatException e) { return off(id); }
    }
    static int count(Settings s) { int n = 0; for (int i = 0; i < SWITCHES; i++) if (chosen(s, i) != off(i)) n++; return n; }
    static void clear(Settings s) { for (int i = 0; i < SWITCHES; i++) if (chosen(s, i) != off(i)) s.set("cheat." + i, "" + off(i)); }
    /** hands the start screen's choices to the game, before it starts */
    static void start(Settings s) { for (int i = 0; i < SWITCHES; i++) if (chosen(s, i) != off(i)) nativeSet(i, chosen(s, i)); }
    private int get(int id) { return set == null ? nativeGet(id) : chosen(set, id); }
    private void put(int id, int v) { if (set == null) nativeSet(id, v); else set.set("cheat." + id, "" + v); }

    static void fill(Activity a, LinearLayout l, Settings set) {
        Cheats c = new Cheats(a, l, set);
        c.note(set != null ? "The game starts with the cheats you choose here. Anything you save with them on stays in your save, so export your saves first."
            : "Changes here count until you close the game. Choose the cheats for every start on the app's start screen.");
        c.head("Player");
        c.item("Infinite health", 0, ON);
        c.item("No reload (the gun stays loaded)", 1, ON);
        c.head("Speed");
        c.item("Game speed (super speed above x1, bullet time below)", 2, SPEED);
        c.note("Money, Grum points, breakthrough points, syringes and grenades from the PC trainer are not in this version: the trainer was made for an older version of the game.");
    }

    private void head(String s) {
        TextView t = Ui.text(a, s, 18, 0xffe9d9a6);
        t.setPadding(Ui.dp(a, 4), Ui.dp(a, 20), 0, 0);
        l.addView(t);
    }
    private void note(String s) {
        TextView t = Ui.text(a, s, 14, Ui.DIM);
        t.setPadding(Ui.dp(a, 4), Ui.dp(a, 8), 0, 0);
        l.addView(t);
    }
    private void item(String name, int id, int kind) {
        int[] v = kind == ON ? new int[]{0, 1} : kind == MULT ? new int[]{100, 200, 300, 500, 1000, 5000}
            : kind == DEFENSE ? new int[]{100, 200, 300, 500, 1000} : new int[]{100, 150, 200, 300, 50, 25};
        Button b = Ui.button(a, "", false, null);
        Runnable show = () -> {
            int n = get(id);
            boolean on = n != v[0];
            String x = n % 100 == 0 ? "x" + n / 100 : "x" + n / 100f;
            b.setText((on ? "✓  " : "") + name + ": " + (kind == ON ? on ? "On" : "Off" : n == 100 ? "Normal" : kind == DEFENSE ? "1/" + n / 100 : x));
            b.setTextColor(on ? 0xff9fe3bf : Ui.TEXT);
        };
        b.setOnClickListener(x -> {
            int n = get(id), i = 0;
            while (i < v.length && v[i] != n) i++;
            put(id, v[(i + 1) % v.length]);
            show.run();
        });
        show.run();
        l.addView(b);
    }
    /** Minus, the value and plus; works with a gamepad, and holding a button goes faster. */
    private void number(String name, int id, int max, int step) {
        TextView t = Ui.text(a, "", 16, Ui.TEXT);
        Runnable show = () -> { int n = nativeGet(id); t.setText(name + ": " + (n < 0 ? id == ITEM ? "no item selected" : "load a game first" : String.format("%,d", n))); };
        t.setPadding(Ui.dp(a, 18), Ui.dp(a, 12), 0, 0);
        l.addView(t);
        LinearLayout row = new LinearLayout(a);
        int[] d = step == 1 ? new int[]{-1, 1, 0} : new int[]{-step * 10, -step, step, step * 10, 0};
        for (int k : d) {
            Button b = Ui.button(a, k == 0 ? "Max" : (k > 0 ? "+" : "-") + shorten(Math.abs(k)), false, null);
            b.setGravity(Gravity.CENTER); b.setTextSize(14); b.setPadding(0, 0, 0, 0);
            LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, Ui.dp(a, 46), 1);
            p.setMargins(Ui.dp(a, 2), Ui.dp(a, 6), Ui.dp(a, 2), 0);
            b.setLayoutParams(p);
            Runnable add = () -> {
                int n = nativeGet(id);
                if (n >= 0) nativeSet(id, k == 0 ? max : (int) Math.max(step == 1 ? 1 : 0, Math.min(max, (long) n + k)));
                show.run();
            };
            b.setOnClickListener(x -> add.run());
            if (k != 0) b.setOnLongClickListener(x -> {
                b.post(new Runnable() { @Override public void run() { if (b.isPressed() && b.isAttachedToWindow()) { add.run(); b.postDelayed(this, 60); } } });
                return true;
            });
            row.addView(b);
        }
        l.addView(row);
        show.run();
    }
    private static String shorten(int n) { return n >= 1000 ? n / 1000 + "k" : "" + n; }
}
