package com.rama.anno;

import android.content.Context;
import java.io.*;
import java.util.Properties;

/** Settings in a plain file, because the launcher and the game run in separate processes. */
final class Settings {
    private final File file;
    private final Properties p = new Properties();

    Settings(Context c) { file = new File(c.getFilesDir(), "settings.txt"); load(); }

    void load() {
        p.clear();
        try (InputStream i = new FileInputStream(file)) { p.load(i); } catch (IOException ignored) { }
    }
    String get(String k, String d) { return p.getProperty(k, d); }
    void set(String k, String v) {
        load();
        p.setProperty(k, v);
        File t = new File(file.getPath() + ".tmp");
        try (OutputStream o = new FileOutputStream(t)) { p.store(o, null); } catch (IOException e) { return; }
        t.renameTo(file);
    }
    /** "nintendo", "xbox" or "ps" */
    String layout() { return "xbox"; }  // the game shows Xbox buttons and confirms with the bottom one
    /** "auto", "on" or "off" */
    int pad() { return layout().equals("nintendo") ? 0 : layout().equals("ps") ? 2 : 1; }
    /** the button that confirms: the right one (A) with the Nintendo layout, else the bottom one */
    int yesKey() { return pad() == Glyph.NINTENDO ? android.view.KeyEvent.KEYCODE_BUTTON_B : android.view.KeyEvent.KEYCODE_BUTTON_A; }
    int noKey() { return pad() == Glyph.NINTENDO ? android.view.KeyEvent.KEYCODE_BUTTON_A : android.view.KeyEvent.KEYCODE_BUTTON_B; }
    /** where the game's rumble goes: "device", "pad" or "off" */
    String rumble() { return get("rumble", "device"); }
    /** "gl" (the device's OpenGL ES driver) or "vk" (ANGLE on Vulkan) */
    String renderer() { return get("renderer", "gl"); }
    /** the custom Vulkan driver's folder in files/drivers, or "" for the system driver */
    String driver() { return get("driver", ""); }
    /** ask for the renderer at every start */
    boolean askRenderer() { return !get("askRenderer", "on").equals("off"); }
    String touch() { return get("touch", "auto"); }
    /** buttons on the second display */
    boolean second() { return get("second", "on").equals("on"); }
    /** touch button opacity in percent */
    int opacity() { try { return Math.max(10, Math.min(100, Integer.parseInt(get("opacity", "100")))); } catch (NumberFormatException e) { return 100; } }
    /** height of the picture the game draws: 1080, 900 or 720; the screen shows it scaled */
    int res() { try { return Integer.parseInt(get("res", "900")); } catch (NumberFormatException e) { return 900; } }
    int cap() { try { return Integer.parseInt(get("cap", "60")); } catch (NumberFormatException e) { return 60; } }
    /** 0 off, 1 FSR, 2 SGSR */
    int up() { try { return Integer.parseInt(get("up", "1")); } catch (NumberFormatException e) { return 1; } }
    /** draw distance: 0 far, 1 medium, 2 near */
    int far() { try { return Integer.parseInt(get("far", "1")); } catch (NumberFormatException e) { return 1; } }
    /** what the game part reads, see game_options in runtime/game.cpp */
    /** gamma x100: 100 is the game's own picture, more is brighter in the dark parts */
    int gamma() { try { return Integer.parseInt(get("gamma", "100")); } catch (NumberFormatException e) { return 100; } }
    /** 1 the game's HDR look (deep shadows, strong colour), 0 a plain look with lifted shadows */
    int hdr() { return get("hdr", "1").equals("0") ? 0 : 1; }
    static final int[] GAMMAS = {100, 110, 120, 135, 150, 175, 200, 80, 90};
    String options() { return "cap " + cap() + " up " + up() + " far " + far() + " gam " + gamma() + " hdr " + hdr(); }
    static final String[] UP_N = {"Off", "FSR", "SGSR"}, FAR_N = {"Far", "Medium", "Near"};
    String game() { return get("game", ""); }

    static File saveDir(Context c) {
        File d = new File(c.getExternalFilesDir(null), "save/locallow/ThinkingStars/Anno/SavesDir");
        d.mkdirs();
        return d;
    }
}
