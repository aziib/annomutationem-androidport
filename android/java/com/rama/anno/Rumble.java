package com.rama.anno;

import android.app.Activity;
import android.content.Context;
import android.os.Build;
import android.os.Handler;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.view.InputDevice;

/** The game's rumble (XInputSetState) on the device's own motor, on the gamepad's, or nowhere, as chosen in the settings. */
final class Rumble implements Runnable {
    private final Activity a; private final Settings set; private final Handler h;
    private Vibrator cur; private int last; private long when;
    Rumble(Activity a, Settings set, Handler h) { this.a = a; this.set = set; this.h = h; }
    void start() { h.removeCallbacks(this); h.post(this); }
    void stop() { h.removeCallbacks(this); off(); }
    private void off() { if (cur != null && last > 0) cur.cancel(); last = 0; }

    @Override public void run() {
        int m = GameActivity.nativeRumble(); String mode = set.rumble();
        int amp = mode.equals("off") ? 0 : Math.min(255, Math.max(m >>> 16, m & 0xffff) * 255 / 65535);
        Vibrator v = mode.equals("pad") ? pad() : mode.equals("device") ? device() : null;
        if (v != cur) { off(); cur = v; }
        if (cur != null) {
            long now = android.os.SystemClock.uptimeMillis();
            if (amp < 6) { if (last > 0) cur.cancel(); last = 0; }
            else if (amp != last || now - when > 90) {  // short pulses renewed while the game keeps the motors on, so a lost stop never leaves it running
                try { cur.vibrate(VibrationEffect.createOneShot(140, cur.hasAmplitudeControl() ? amp : VibrationEffect.DEFAULT_AMPLITUDE)); } catch (RuntimeException ignored) { }
                last = amp; when = now;
            }
        }
        h.postDelayed(this, 40);
    }
    private Vibrator device() {
        Vibrator v = Build.VERSION.SDK_INT >= 31 ? ((VibratorManager) a.getSystemService(Context.VIBRATOR_MANAGER_SERVICE)).getDefaultVibrator() : (Vibrator) a.getSystemService(Context.VIBRATOR_SERVICE);
        return v != null && v.hasVibrator() ? v : null;
    }
    private Vibrator pad() {
        for (int id : InputDevice.getDeviceIds()) {
            InputDevice d = InputDevice.getDevice(id);
            if (d == null || !d.supportsSource(InputDevice.SOURCE_GAMEPAD)) continue;
            Vibrator v = Build.VERSION.SDK_INT >= 31 ? d.getVibratorManager().getDefaultVibrator() : d.getVibrator();
            if (v != null && v.hasVibrator()) return v;
        }
        return null;
    }
    /** true if a connected gamepad has a motor */
    static boolean padHas() {
        for (int id : InputDevice.getDeviceIds()) { InputDevice d = InputDevice.getDevice(id); if (d != null && d.supportsSource(InputDevice.SOURCE_GAMEPAD) && (Build.VERSION.SDK_INT >= 31 ? d.getVibratorManager().getVibratorIds().length > 0 : d.getVibrator().hasVibrator())) return true; }
        return false;
    }
}
