package com.a7boxes;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Matrix;
import java.io.File;
import java.io.RandomAccessFile;
import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * The thumbnails for the list of photos. They come from the RAW files themselves: each holds a JPEG of 160 x 120 (about 7 KB, in its second
 * directory), so nothing big is read. A thread of its own, behind all others, loads what is on the screen first and then one screen to each side.
 */
abstract class Thumbs extends Thread {
    private static final int ROOM = 90;                         /* thumbnails kept, 34 KB each */
    private final File dcim;
    private final List<Raws.Shot> shots;
    private final LinkedHashMap<Integer, Bitmap> have = new LinkedHashMap<Integer, Bitmap>(ROOM, .75f, true);      /* null: there is none */
    private Map<String, File> files;
    private int from, n;
    private boolean stop;

    Thumbs(File card, List<Raws.Shot> shots) { super("thumbs"); dcim = new File(card, "DCIM"); this.shots = shots; setDaemon(true); setPriority(MIN_PRIORITY); }

    /** a thumbnail that is on the screen has come; called on this thread */
    abstract void came();
    /** for a photo whose file has none */
    abstract Bitmap other(Raws.Shot s);

    /** null: not there yet, or none */
    synchronized Bitmap get(int i) { return have.get(i); }

    /** what the list shows now */
    synchronized void see(int from, int n) { if (from != this.from || n != this.n) { this.from = from; this.n = n; notifyAll(); } }

    synchronized void end() { stop = true; notifyAll(); }

    private boolean lacks(int i) { return i >= 0 && i < shots.size() && !have.containsKey(i); }

    private synchronized int next() throws InterruptedException {
        while (!stop) {
            for (int i = from; i < from + n; i++) if (lacks(i)) return i;
            for (int k = 0; k < n; k++) { if (lacks(from + n + k)) return from + n + k; if (lacks(from - 1 - k)) return from - 1 - k; }
            wait();
        }
        return -1;
    }

    @Override public void run() {
        try {
            for (int i; (i = next()) >= 0; ) {
                Bitmap b = null; Raws.Shot s = shots.get(i);
                try { if (files == null) files = files(); File f = files.get(key(s.folder, s.file)); if (f != null) b = read(f); } catch (Throwable t) { /* none, then */ }
                try { if (b == null) b = other(s); } catch (Throwable t) { /* none, then */ }
                boolean seen;
                synchronized (this) {
                    if (stop) return;
                    have.put(i, b); if (have.size() > ROOM) have.remove(have.keySet().iterator().next());
                    seen = i >= from && i < from + n;
                }
                if (seen) came();
            }
        } catch (InterruptedException e) { /* the end */ }
    }

    private static String key(int folder, int file) { return folder + "-" + file % 10000; }

    /** the RAW files on the card. Only the last four digits are sure: DSC03362.ARW, or _DSC3362.ARW in Adobe RGB */
    private Map<String, File> files() {
        Map<String, File> m = new HashMap<String, File>(); File[] d = dcim.listFiles();
        for (int k = 0; d != null && k < d.length; k++) {
            String[] l = d[k].getName().matches("\\d{3}.*") ? d[k].list() : null;
            for (int i = 0; l != null && i < l.length; i++) if (l[i].matches("(?i).{4}\\d{4}\\.arw")) {
                String id = key(Integer.parseInt(d[k].getName().substring(0, 3)), Integer.parseInt(l[i].substring(4, 8)));
                m.put(id, m.containsKey(id) ? null : new File(d[k], l[i]));                 /* two with one number: not sure which */
            }
        }
        return m;
    }

    private static int u(byte[] b, int o, int n) { int v = 0; for (int i = n - 1; i >= 0; i--) v = v << 8 | b[o + i] & 255; return v; }

    /** the thumbnail in a RAW file, upright and without its black bars; null if the file is not as expected */
    static Bitmap read(File f) throws Exception {
        RandomAccessFile r = new RandomAccessFile(f, "r");
        try {
            byte[] h = new byte[8]; r.readFully(h); if (u(h, 0, 4) != 0x2a4949) return null;
            long dir = u(h, 4, 4) & 0xffffffffL; int mark = 1, at = 0, len = 0;
            for (int k = 0; k < 2; k++) {
                if (dir < 8 || dir > r.length() - 6) return null;
                byte[] c = new byte[2]; r.seek(dir); r.readFully(c); int n = u(c, 0, 2); byte[] e = new byte[12 * n + 4]; r.readFully(e);
                for (int i = 0; i < n; i++) {
                    int tag = u(e, 12 * i, 2), v = u(e, 12 * i + 8, 4);
                    if (k == 0 && tag == 0x112) mark = v & 0xffff;
                    if (k == 1 && tag == 0x201) at = v; if (k == 1 && tag == 0x202) len = v;
                }
                dir = u(e, 12 * n, 4) & 0xffffffffL;
            }
            if (at < 8 || len < 4 || len > 65536) return null;
            byte[] b = new byte[len]; r.seek(at); r.readFully(b);
            BitmapFactory.Options o = new BitmapFactory.Options(); o.inPreferredConfig = Bitmap.Config.RGB_565;
            Bitmap m = BitmapFactory.decodeByteArray(b, 0, len, o); if (m == null) return null;
            int w = m.getWidth(), hh = m.getHeight(), in = Math.min(hh, w * 2 / 3); Matrix x = new Matrix(); x.setRotate(mark == 6 ? 90 : mark == 3 ? 180 : mark == 8 ? 270 : 0);
            return Bitmap.createBitmap(m, 0, (hh - in + 1) / 2, w, in, x, true);
        } finally { r.close(); }
    }
}
