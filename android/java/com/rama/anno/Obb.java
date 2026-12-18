package com.rama.anno;

import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.os.Environment;
import android.provider.OpenableColumns;
import java.io.*;
import java.util.ArrayList;
import java.util.List;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** The game's files in the app's own OBB folder (Android/obb/com.rama.anno) on the device or the SD card, unpacked from a zip of the Windows Steam copy. */
final class Obb {
    static final class Job { volatile boolean cancel; }
    interface Progress { void at(long done, long all, String name); }

    /** The OBB folders that can be written now: the device first, then an SD card if there is one */
    static File[] places(Context c) {
        List<File> o = new ArrayList<>();
        File[] all = c.getObbDirs();
        if (all != null) for (File f : all) if (f != null && Environment.MEDIA_MOUNTED.equals(Environment.getExternalStorageState(f))) { f.mkdirs(); o.add(f); }
        if (o.isEmpty()) { File f = c.getObbDir(); f.mkdirs(); o.add(f); }
        return o.toArray(new File[0]);
    }
    static boolean onCard(Context c, String game) {
        File[] p = places(c);
        for (int i = 1; i < p.length; i++) if (game.startsWith(p[i].getPath())) return true;
        return false;
    }
    static void delete(File f) {
        File[] fs = f.listFiles();
        if (fs != null) for (File x : fs) delete(x);
        f.delete();
    }
    private static long size(Context c, Uri u) {
        try (Cursor q = c.getContentResolver().query(u, new String[]{OpenableColumns.SIZE}, null, null, null)) {
            if (q != null && q.moveToFirst() && !q.isNull(0)) return q.getLong(0);
        } catch (RuntimeException ignored) { }
        return -1;
    }
    private static final class Counted extends FilterInputStream {
        long n;
        Counted(InputStream i) { super(i); }
        @Override public int read() throws IOException { int b = super.read(); if (b >= 0) n++; return b; }
        @Override public int read(byte[] b, int o, int l) throws IOException { int k = super.read(b, o, l); if (k > 0) n += k; return k; }
        @Override public long skip(long k) throws IOException { long s = super.skip(k); n += s; return s; }
    }

    /** Unpacks; returns the game folder (starts with "/") or what went wrong. The old game folder is replaced only when the new one is complete. */
    static String install(Context c, Uri zip, File place, Job job, Progress p) throws IOException {
        long all = size(c, zip);
        if (all > 0 && place.getUsableSpace() < all + all / 10 + (64L << 20))  // unpacked it is about 9% larger
            return String.format(java.util.Locale.US, "Not enough room: the game needs about %.1f GB and only %.1f GB are free there.", (all + all / 10) / 1073741824.0, place.getUsableSpace() / 1073741824.0);
        File tmp = new File(place, "unpacking");
        delete(tmp); tmp.mkdirs();
        byte[] buf = new byte[1 << 20];
        long shown = 0; int files = 0;
        try (Counted cin = new Counted(new BufferedInputStream(c.getContentResolver().openInputStream(zip), 1 << 20));
             ZipInputStream z = new ZipInputStream(cin)) {
            for (ZipEntry e; (e = z.getNextEntry()) != null; ) {
                if (job.cancel) { delete(tmp); return "The install was cancelled."; }
                String n = e.getName().replace('\\', '/');
                if (n.contains("../") || n.startsWith("/") || n.contains(":")) continue;  // never outside the folder
                String low = n.toLowerCase(java.util.Locale.ROOT);
                if (low.contains("digital_artbook") || low.endsWith("unitycrashhandler64.exe")) continue;  // the game does not read these
                File f = new File(tmp, n);
                if (e.isDirectory()) { f.mkdirs(); continue; }
                f.getParentFile().mkdirs();
                try (OutputStream o = new BufferedOutputStream(new FileOutputStream(f), 1 << 20)) {
                    for (int k; (k = z.read(buf)) > 0; ) {
                        o.write(buf, 0, k);
                        if (cin.n - shown > (8 << 20)) { shown = cin.n; p.at(cin.n, all, n); if (job.cancel) break; }
                    }
                }
                files++;
            }
        } catch (IOException e) { delete(tmp); throw e; }
        if (job.cancel) { delete(tmp); return "The install was cancelled."; }
        File root = find(tmp, 3);
        if (root == null) { delete(tmp); return "Anno.exe was not found in this zip (" + files + " files). Zip the game folder from your Steam library: the one with Anno.exe and Anno_Data."; }
        if (!new File(root, "Anno_Data").isDirectory()) { delete(tmp); return "The zip has Anno.exe but no Anno_Data folder. Zip the whole game folder."; }
        File game = new File(place, "game"), old = new File(place, "old");
        delete(old);
        if (game.exists() && !game.renameTo(old)) { delete(tmp); return "The old game data could not be replaced."; }
        if (!root.renameTo(game)) { if (old.exists()) old.renameTo(game); delete(tmp); return "The unpacked game could not be moved in place."; }
        delete(old); delete(tmp);
        return game.getPath();
    }
    /** the folder with Anno.exe, at most depth folders down */
    private static File find(File d, int depth) {
        if (new File(d, "Anno.exe").isFile()) return d;
        if (depth == 0) return null;
        File[] fs = d.listFiles();
        if (fs != null) for (File f : fs) if (f.isDirectory()) { File r = find(f, depth - 1); if (r != null) return r; }
        return null;
    }
}
