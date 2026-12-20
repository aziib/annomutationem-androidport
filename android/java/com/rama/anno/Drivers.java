package com.rama.anno;

import android.content.Context;
import android.net.Uri;
import org.json.JSONObject;
import java.io.*;
import java.util.ArrayList;
import java.util.List;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** Custom Vulkan drivers for the Vulkan renderer: zips in the usual format of emulators (a meta.json naming the driver's .so, such as Turnip),
 *  unpacked into the app's own files, because Android only loads code from there. */
final class Drivers {
    static final class Driver { final File dir; final String name, lib, about; Driver(File d, String n, String l, String a) { dir = d; name = n; lib = l; about = a; } }

    static File root(Context c) { File d = new File(c.getFilesDir(), "drivers"); d.mkdirs(); return d; }

    /** whether this APK has the Vulkan renderer in it */
    static boolean vulkan(Context c) { return new File(c.getApplicationInfo().nativeLibraryDir, "libmain_vk.so").exists(); }

    static List<Driver> list(Context c) {
        List<Driver> r = new ArrayList<>();
        File[] ds = root(c).listFiles(); if (ds == null) return r;
        java.util.Arrays.sort(ds);
        for (File d : ds) { Driver x = read(d); if (x != null) r.add(x); }
        return r;
    }
    static Driver find(Context c, String folder) { if (folder == null || folder.isEmpty()) return null; return read(new File(root(c), folder)); }

    private static Driver read(File d) {
        try {
            JSONObject m = new JSONObject(new String(java.nio.file.Files.readAllBytes(new File(d, "meta.json").toPath()), "UTF-8"));
            String lib = m.getString("libraryName");
            if (!new File(d, lib).isFile()) return null;
            return new Driver(d, m.optString("name", d.getName()), lib, m.optString("driverVersion", ""));
        } catch (Exception e) { return null; }
    }

    /** Unpacks a driver zip; returns the driver, or throws with a message for the player */
    static Driver importZip(Context c, Uri u) throws IOException {
        File tmp = new File(root(c), ".new"); delete(tmp); tmp.mkdirs();
        try (ZipInputStream z = new ZipInputStream(new BufferedInputStream(c.getContentResolver().openInputStream(u)))) {
            ZipEntry e; byte[] buf = new byte[1 << 16];
            while ((e = z.getNextEntry()) != null) {
                if (e.isDirectory()) continue;
                String n = new File(e.getName()).getName();  // the files of a driver zip sit at its top; folders inside are flattened
                if (n.isEmpty() || n.startsWith(".")) continue;
                try (OutputStream o = new FileOutputStream(new File(tmp, n))) { int k; while ((k = z.read(buf)) > 0) o.write(buf, 0, k); }
            }
        }
        Driver d = read(tmp);
        if (d == null) { delete(tmp); throw new IOException("This zip is not a Vulkan driver: it needs a meta.json that names the driver's .so file (libraryName), and that file."); }
        String folder = d.name.replaceAll("[^A-Za-z0-9._-]+", "_"); if (folder.isEmpty()) folder = "driver";
        File to = new File(root(c), folder); delete(to);
        if (!tmp.renameTo(to)) { delete(tmp); throw new IOException("Could not keep the driver."); }
        for (File f : to.listFiles()) { f.setReadOnly(); }  // Android 14 and later only load code from files that cannot be written
        return read(to);
    }

    static void delete(File f) { File[] k = f.listFiles(); if (k != null) for (File x : k) delete(x); f.delete(); }
}
