package com.rama.anno;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.view.Gravity;
import android.view.View;
import android.view.KeyEvent;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;
import java.io.*;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipOutputStream;

public final class LauncherActivity extends Activity {
    private static final int PICK_GAME = 1, IMPORT_SAVE = 2, EXPORT_SAVE = 3, IMPORT_DRIVER = 4;
    private static final String SAVE_NAME = "(?i)(GameData|_auto|_save\\d+)\\.db";
    private static final String EXE = "Anno.exe", DATA = "Anno_Data";
    private Settings set;
    private TextView status, gameCheck, saveCheck;
    private Button rend, drv, ask, delDrv;
    private Button start, touch, rumble, second, cheats, res, cap, up, far, hdr, gam;
    private boolean onCheats;
    private LayoutRow.Sample preview;
    private ScrollView main;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        if (!isTaskRoot()) { finish(); return; }  // the icon was tapped while a game is running: go back to it
        set = new Settings(this);
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        int p = Ui.dp(this, 28);
        l.setPadding(p, p, p, p);
        l.addView(Ui.text(this, "Anno: Mutationem", 28, Ui.TEXT));
        l.addView(gameCheck = check());
        l.addView(status = Ui.text(this, "", 14, Ui.DIM));
        status.setPadding(Ui.dp(this, 30), 0, 0, 0);
        l.addView(saveCheck = check());
        l.addView(start = Ui.button(this, "Start game", true, v -> startGame()));
        l.addView(Ui.button(this, "Install the game (OBB) from a zip", false, v -> askInstall()));
        l.addView(Ui.button(this, "Delete the installed game data", false, v -> askDelete()));
        l.addView(touch = Ui.button(this, "", false, v -> {
            set.set("touch", set.touch().equals("auto") ? "on" : set.touch().equals("on") ? "off" : "auto");
            refresh();
        }));
        l.addView(rumble = Ui.button(this, "", false, v -> {
            set.set("rumble", set.rumble().equals("device") ? "pad" : set.rumble().equals("pad") ? "off" : "device");
            refresh();
        }));
        l.addView(second = Ui.button(this, "", false, v -> {
            set.set("second", set.second() ? "off" : "on");
            refresh();
        }));
        l.addView(cheats = Ui.button(this, "", false, v -> openCheats()));
        TextView sp = Ui.text(this, "Speed", 20, Ui.TEXT); sp.setPadding(0, Ui.dp(this, 26), 0, 0); l.addView(sp);
        l.addView(cap = Ui.button(this, "", false, v -> { int[] c = {30, 40, 45, 60, 90, 120}; int i = 0; while (i < c.length && c[i] != set.cap()) i++; set.set("cap", "" + c[(i + 1) % c.length]); refresh(); }));
        l.addView(res = Ui.button(this, "", false, v -> { set.set("res", set.res() == 1080 ? "900" : set.res() == 900 ? "720" : "1080"); refresh(); }));
        l.addView(up = Ui.button(this, "", false, v -> { set.set("up", "" + (set.up() + 1) % 3); refresh(); }));
        l.addView(far = Ui.button(this, "", false, v -> { set.set("far", "" + (set.far() + 1) % 3); refresh(); }));
        TextView pic = Ui.text(this, "Picture", 20, Ui.TEXT); pic.setPadding(0, Ui.dp(this, 26), 0, 0); l.addView(pic);
        l.addView(hdr = Ui.button(this, "", false, v -> { set.set("hdr", set.hdr() == 1 ? "0" : "1"); refresh(); }));
        l.addView(gam = Ui.button(this, "", false, v -> { int[] g = Settings.GAMMAS; int i = 0; while (i < g.length && g[i] != set.gamma()) i++; set.set("gamma", "" + g[(i + 1) % g.length]); refresh(); }));
        TextView gr = Ui.text(this, "Renderer", 20, Ui.TEXT); gr.setPadding(0, Ui.dp(this, 26), 0, 0); l.addView(gr);
        l.addView(rend = Ui.button(this, "", false, v -> { if (!Drivers.vulkan(this)) { say("This build of the app has no Vulkan renderer."); return; } set.set("renderer", set.renderer().equals("vk") ? "gl" : "vk"); refresh(); }));
        l.addView(drv = Ui.button(this, "", false, v -> {
            List<Drivers.Driver> ds = Drivers.list(this); String[] k = new String[ds.size() + 1]; k[0] = ""; for (int i = 0; i < ds.size(); i++) k[i + 1] = ds.get(i).dir.getName();
            int i = java.util.Arrays.asList(k).indexOf(set.driver()); set.set("driver", k[(i + 1) % k.length]); refresh(); }));
        l.addView(Ui.button(this, "Import a Vulkan driver (zip)", false, v -> startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), IMPORT_DRIVER)));
        l.addView(delDrv = Ui.button(this, "", false, v -> {
            Drivers.Driver d = Drivers.find(this, set.driver()); if (d == null) return;
            new AlertDialog.Builder(this).setMessage("Delete the driver " + d.name + "?").setPositiveButton("Delete", (x, y) -> { Drivers.delete(d.dir); set.set("driver", ""); refresh(); }).setNegativeButton("Cancel", null).show(); }));
        l.addView(ask = Ui.button(this, "", false, v -> { set.set("askRenderer", set.askRenderer() ? "off" : "on"); refresh(); }));
        TextView ot = Ui.text(this, "", 16, Ui.TEXT);
        ot.setPadding(Ui.dp(this, 18), Ui.dp(this, 16), 0, 0);
        SeekBar bar = new SeekBar(this);
        preview = new LayoutRow.Sample(this);
        bar.setMax(18); bar.setKeyProgressIncrement(1);  // 10% to 100% in steps of 5
        bar.setPadding(Ui.dp(this, 24), Ui.dp(this, 12), Ui.dp(this, 24), Ui.dp(this, 12));
        bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onProgressChanged(SeekBar s, int v, boolean user) {
                int o = 10 + v * 5;
                ot.setText("Touch button opacity: " + o + "%"); preview.setAlpha(o / 100f);
                if (user) set.set("opacity", "" + o);
            }
            @Override public void onStartTrackingTouch(SeekBar s) { }
            @Override public void onStopTrackingTouch(SeekBar s) { }
        });
        ot.setText("Touch button opacity: " + set.opacity() + "%"); preview.setAlpha(set.opacity() / 100f); bar.setProgress(set.opacity() / 5 - 2);
        l.addView(ot); l.addView(bar); l.addView(preview, new LinearLayout.LayoutParams(-1, Ui.dp(this, 84)));
        l.addView(Ui.button(this, "Import saves from a zip", false, v ->
            startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), IMPORT_SAVE)));
        l.addView(Ui.button(this, "Export saves to a zip", false, v ->
            startActivityForResult(new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("application/zip").putExtra(Intent.EXTRA_TITLE, "anno-saves.zip"), EXPORT_SAVE)));
        setContentView(main = page(l));
        start.requestFocus();
    }
    private ScrollView page(LinearLayout l) {
        ScrollView s = new ScrollView(this);
        FrameLayout f = new FrameLayout(this);
        f.addView(l, new FrameLayout.LayoutParams(Math.min(Ui.dp(this, 620), getResources().getDisplayMetrics().widthPixels), -2, Gravity.CENTER_HORIZONTAL));
        s.addView(f);
        return s;
    }
    private void openCheats() {
        onCheats = true;
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        int p = Ui.dp(this, 28);
        l.setPadding(p, p, p, p);
        l.addView(Ui.text(this, "Cheats", 28, Ui.TEXT));
        Button done = Ui.button(this, "Done", true, v -> closeCheats());
        l.addView(done);
        l.addView(Ui.button(this, "Turn all cheats off", false, v -> { Cheats.clear(set); openCheats(); }));
        Cheats.fill(this, l, set);
        setContentView(page(l));
        done.requestFocus();
    }
    private void closeCheats() {
        onCheats = false;
        setContentView(main);
        refresh();
        cheats.requestFocus();
    }
    @Override public void onBackPressed() { if (onCheats) closeCheats(); else super.onBackPressed(); }
    @Override protected void onResume() { super.onResume(); set.load(); refresh(); }

    private TextView check() {
        TextView t = Ui.text(this, "", 17, Ui.TEXT);
        t.setPadding(0, Ui.dp(this, 10), 0, Ui.dp(this, 2));
        return t;
    }
    private static void mark(TextView t, boolean ok, String s) {
        android.text.SpannableString x = new android.text.SpannableString((ok ? "\u2714" : "\u25CB") + "  " + s);
        x.setSpan(new android.text.style.ForegroundColorSpan(ok ? 0xff6fe0a8 : Ui.DIM), 0, 1, 0);
        t.setText(x);
    }

    /** null when the installed game data is usable, otherwise what is wrong with it */
    private String problem(String dir) {
        if (dir.isEmpty() || !new File(dir).isDirectory()) return "Not installed yet. Press Start game or \"Install the game (OBB) from a zip\" and choose a zip of your Windows Steam copy.";
        if (!new File(dir, EXE).isFile()) return "\"" + EXE + "\" is missing in " + dir + ". Install the game again.";
        if (!new File(dir, DATA).isDirectory()) return "The folder \"" + DATA + "\" is missing in " + dir + ". Install the game again.";
        return null;
    }
    void refresh() {
        String e = problem(set.game());
        mark(gameCheck, e == null, e == null ? "Game data (OBB) installed" + (Obb.onCard(this, set.game()) ? " on the SD card" : " on the device") : "Game data (OBB) not installed");
        status.setText(e != null ? e : set.game());
        int n = 0;
        boolean sys = false;
        File[] fs = Settings.saveDir(this).listFiles();
        if (fs != null) for (File f : fs) if (f.length() > 0 && f.getName().matches(SAVE_NAME)) { if (f.getName().equalsIgnoreCase("GameData.db")) sys = true; else n++; }
        mark(saveCheck, n > 0, n > 0 ? "Save files: " + n : sys ? "No saved games yet (only game settings)" : "No saves yet");
        start.setAlpha(e == null ? 1 : 0.5f);
        preview.setStyle(set.pad());
        rumble.setText("Rumble: " + (set.rumble().equals("device") ? "On the device" : set.rumble().equals("pad") ? "On the gamepad" + (Rumble.padHas() ? "" : " (no gamepad with rumble found now)") : "Off"));
        touch.setText("Touch buttons: " + (set.touch().equals("auto") ? "Only without a gamepad" : set.touch().equals("on") ? "Always" : "Never"));
        res.setText("Picture size: " + (set.res() == 1080 ? "1080p (sharpest)" : set.res() == 900 ? "900p (balanced)" : "720p (fastest)") + ", menus and texts stay sharp");
        cap.setText("FPS cap: " + set.cap());
        up.setText("Upscaler: " + Settings.UP_N[Math.max(0, Math.min(2, set.up()))] + (set.res() == 1080 ? " (only used below 1080p)" : ""));
        far.setText("Draw distance: " + Settings.FAR_N[Math.max(0, Math.min(2, set.far()))] + " (Near leaves out more small far things)");
        hdr.setText("HDR: " + (set.hdr() == 1 ? "On (the game's own look: deep shadows, strong colour)" : "Off (plain look, brighter shadows, softer colour)"));
        gam.setText(String.format(java.util.Locale.US, "Gamma: %.2f (more is brighter in the dark parts, 1.00 is the game's own)", set.gamma() / 100f));
        boolean hasVk = Drivers.vulkan(this); Drivers.Driver dv = Drivers.find(this, set.driver());
        rend.setText("Renderer: " + (!hasVk ? "OpenGL (no Vulkan in this build)" : set.renderer().equals("vk") ? "Vulkan (ANGLE)" : "OpenGL (the device's own driver)"));
        drv.setText("Vulkan driver: " + (dv == null ? "System" : dv.name + (dv.about.isEmpty() ? "" : " (" + dv.about + ")")));
        delDrv.setText(dv == null ? "Delete the selected driver (none chosen)" : "Delete the driver " + dv.name); delDrv.setEnabled(dv != null);
        ask.setText("Ask for the renderer at start: " + (set.askRenderer() ? "On" : "Off"));
        for (View x : new View[]{drv, delDrv, ask}) x.setVisibility(hasVk ? View.VISIBLE : View.GONE);
        int on = Cheats.count(set);
        cheats.setText("Cheats: " + (on == 0 ? "Off" : on + " on"));
        second.setText("Second screen buttons: " + (set.second() ? "On" : "Off") + (SecondScreen.find(this, getWindowManager().getDefaultDisplay()) == null ? " (no second display found)" : ""));
    }
    private void startGame() {
        if (problem(set.game()) != null) { askInstall(); return; }
        if (!set.askRenderer() || !Drivers.vulkan(this)) { play(); return; }
        List<Drivers.Driver> ds = Drivers.list(this);
        String[] names = new String[ds.size() + 2]; String[][] pick = new String[names.length][];
        names[0] = "OpenGL (the device's own driver)"; pick[0] = new String[]{"gl", set.driver()};
        names[1] = "Vulkan (system driver)"; pick[1] = new String[]{"vk", ""};
        for (int i = 0; i < ds.size(); i++) { names[i + 2] = "Vulkan (" + ds.get(i).name + ")"; pick[i + 2] = new String[]{"vk", ds.get(i).dir.getName()}; }
        int now = 0; for (int i = 1; i < pick.length; i++) if (set.renderer().equals("vk") && pick[i][1].equals(set.driver())) now = i;
        final int[] sel = {now};
        new AlertDialog.Builder(this).setTitle("Renderer")
                .setSingleChoiceItems(names, now, (x, i) -> sel[0] = i)
                .setPositiveButton("Start", (x, y) -> { set.set("renderer", pick[sel[0]][0]); set.set("driver", pick[sel[0]][1]); refresh(); play(); })
                .setNeutralButton("Start, don't ask again", (x, y) -> { set.set("renderer", pick[sel[0]][0]); set.set("driver", pick[sel[0]][1]); set.set("askRenderer", "off"); refresh(); play(); })
                .setNegativeButton("Cancel", null).show();
    }
    private void play() { startActivity(new Intent(this, GameActivity.class)); }
    // ---- installing: the zip of the Windows Steam copy is unpacked into the app's OBB folder on the device or the SD card, and the game is read from there
    private File target;
    private void askInstall() {
        File[] dirs = Obb.places(this);
        String[] names = new String[dirs.length];
        for (int i = 0; i < dirs.length; i++) names[i] = (i == 0 ? "On the device" : "On the SD card") + String.format(Locale.US, " (%.1f GB free)", dirs[i].getUsableSpace() / 1073741824.0);
        new AlertDialog.Builder(this).setTitle("Install OBB")
            .setMessage(null)
            .setItems(names, (d, w) -> {
                target = dirs[w];
                new AlertDialog.Builder(this).setTitle("Install OBB")
                    .setMessage("Choose a zip of your Windows Steam copy of Anno: Mutationem (the folder with Anno.exe and Anno_Data, zipped on the PC). It is unpacked " + (w == 0 ? "on the device" : "on the SD card") + "; the zip itself is left alone and can be deleted afterwards. The game needs about 10 GB.")
                    .setPositiveButton("Choose the zip", (x, y) -> startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), PICK_GAME))
                    .setNegativeButton("Cancel", null).show();
            })
            .setNegativeButton("Cancel", null).show();
    }
    private void askDelete() {
        String g = set.game();
        if (g.isEmpty() || !new File(g).exists()) { say("No game data is installed."); return; }
        new AlertDialog.Builder(this).setTitle("Delete the game data").setMessage("Delete the installed game in " + g + "? Your saves are kept. You can install it again from the zip.")
            .setPositiveButton("Delete", (d, w) -> {
                AlertDialog busy = new AlertDialog.Builder(this).setMessage("Deleting\u2026").setCancelable(false).show();
                new Thread(() -> { Obb.delete(new File(g)); runOnUiThread(() -> { busy.dismiss(); set.set("game", ""); refresh(); }); }).start();
            }).setNegativeButton("Cancel", null).show();
    }
    private void install(Uri zip) {
        if (target == null) target = Obb.places(this)[0];
        TextView t = Ui.text(this, "Starting\u2026", 16, Ui.TEXT);
        int p = Ui.dp(this, 24); t.setPadding(p, p, p, p);
        android.widget.ProgressBar bar = new android.widget.ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(1000); bar.setPadding(p, 0, p, p);
        LinearLayout box = new LinearLayout(this); box.setOrientation(LinearLayout.VERTICAL); box.addView(t); box.addView(bar);
        Obb.Job job = new Obb.Job();
        AlertDialog d = new AlertDialog.Builder(this).setTitle("Installing OBB").setView(box).setCancelable(false)
            .setNegativeButton("Cancel", (x, w) -> job.cancel = true).show();
        getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        new Thread(() -> {
            String r;
            try { r = Obb.install(this, zip, target, job, (done, all, name) -> runOnUiThread(() -> {
                bar.setProgress(all > 0 ? (int) (done * 1000 / all) : 0);
                t.setText(String.format(Locale.US, "%.1f of %.1f GB read\n%s", done / 1073741824.0, all / 1073741824.0, name));
            })); }
            catch (Exception e) { r = "The install stopped: " + e.getMessage(); }
            String res = r;
            runOnUiThread(() -> {
                getWindow().clearFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                d.dismiss();
                if (res.startsWith("/")) { String was = set.game(); if (!was.isEmpty() && !was.equals(res) && was.contains("/Android/obb/" + getPackageName() + "/")) new Thread(() -> Obb.delete(new File(was))).start(); set.set("game", res); refresh(); start.requestFocus(); say("The game is installed. Press Start game."); }
                else { refresh(); say(res); }
            });
        }).start();
    }

    @Override protected void onActivityResult(int req, int res, Intent d) {
        super.onActivityResult(req, res, d);
        if (res != RESULT_OK || d == null || d.getData() == null) return;
        Uri u = d.getData();
        if (req == IMPORT_SAVE) { importSaves(u); return; }
        if (req == EXPORT_SAVE) { exportSaves(u); return; }
        if (req == IMPORT_DRIVER) {
            try { Drivers.Driver dv = Drivers.importZip(this, u); set.set("driver", dv.dir.getName()); if (Drivers.vulkan(this)) set.set("renderer", "vk"); refresh(); say("Driver imported: " + dv.name + (dv.about.isEmpty() ? "" : "\n" + dv.about) + "\n\nIt is used with the Vulkan renderer."); }
            catch (Exception e) { say("The driver could not be imported: " + e.getMessage()); }
            return;
        }
        install(u);
    }
    private void say(String s) { new AlertDialog.Builder(this).setMessage(s).setPositiveButton("OK", null).show(); }

    private void importSaves(Uri u) {
        List<String> names = new ArrayList<>();
        File tmp = new File(getCacheDir(), "import");
        tmp.mkdirs();
        try (ZipInputStream z = new ZipInputStream(new BufferedInputStream(getContentResolver().openInputStream(u)))) {
            for (ZipEntry e; (e = z.getNextEntry()) != null; ) {
                String n = e.getName().replace('\\', '/');
                n = n.substring(n.lastIndexOf('/') + 1);
                if (e.isDirectory() || !n.matches(SAVE_NAME)) continue;
                n = proper(n);
                long total = 0;
                try (OutputStream o = new FileOutputStream(new File(tmp, n))) {
                    byte[] b = new byte[65536];
                    for (int k; (k = z.read(b)) > 0; ) {
                        total += k;
                        if (total > 256 << 20) throw new IOException(n + " is too large to be a save");
                        o.write(b, 0, k);
                    }
                }
                if (!names.contains(n)) names.add(n);
            }
        } catch (Exception e) { say("The zip could not be read: " + e.getMessage()); return; }
        if (names.isEmpty()) { say("No Anno: Mutationem saves were found in this zip. They are named like _save0.db, _auto.db and GameData.db. On a PC they are in %USERPROFILE%\\AppData\\LocalLow\\ThinkingStars\\Anno\\SavesDir."); return; }
        new AlertDialog.Builder(this).setTitle("Import saves")
            .setMessage("Import " + String.join(", ", names) + "? Saves with the same name are replaced, and the old ones are kept as .bak files.")
            .setPositiveButton("Import", (d, w) -> {
                File dir = Settings.saveDir(this);
                try {
                    for (String n : names) {
                        File to = new File(dir, n);
                        if (to.exists()) {
                            File bak = new File(dir, n + ".bak");
                            bak.delete();
                            if (!to.renameTo(bak)) throw new IOException("could not back up " + n);
                        }
                        try (InputStream i = new FileInputStream(new File(tmp, n)); OutputStream o = new FileOutputStream(to)) { copy(i, o); }
                    }
                    refresh();
                    say("Imported " + names.size() + (names.size() == 1 ? " file." : " files."));
                } catch (IOException e) { say("Import failed: " + e.getMessage()); }
            }).setNegativeButton("Cancel", null).show();
    }
    private static String proper(String n) { n = n.toLowerCase(Locale.ROOT); return n.equals("gamedata.db") ? "GameData.db" : n; }
    private void exportSaves(Uri u) {
        int n = 0;
        File[] fs = Settings.saveDir(this).listFiles();
        try (ZipOutputStream z = new ZipOutputStream(new BufferedOutputStream(getContentResolver().openOutputStream(u)))) {
            if (fs != null) for (File f : fs) if (f.getName().matches(SAVE_NAME)) {
                z.putNextEntry(new ZipEntry(f.getName()));
                try (InputStream i = new FileInputStream(f)) { copy(i, z); }
                z.closeEntry();
                n++;
            }
        } catch (Exception e) { say("Export failed: " + e.getMessage()); return; }
        say(n == 0 ? "There are no saves yet, so the zip is empty." : "Exported " + n + (n == 1 ? " file." : " files."));
    }
    private static void copy(InputStream i, OutputStream o) throws IOException {
        byte[] b = new byte[65536];
        for (int k; (k = i.read(b)) > 0; ) o.write(b, 0, k);
    }

    @Override public boolean dispatchKeyEvent(KeyEvent e) {  // gamepad A presses the focused button
        if (e.getKeyCode() == set.yesKey()) e = new KeyEvent(e.getAction(), KeyEvent.KEYCODE_DPAD_CENTER);
        return super.dispatchKeyEvent(e);
    }
}
