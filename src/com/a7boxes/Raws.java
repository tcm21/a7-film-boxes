package com.a7boxes;

import android.content.ContentResolver;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Matrix;
import android.net.Uri;
import android.os.Handler;
import android.os.HandlerThread;
import java.io.BufferedInputStream;
import java.io.InputStream;
import java.lang.reflect.InvocationHandler;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

/** RAW photos in the camera's database, developed and saved by Sony's own functions, reached by reflection. The camera must be closed. */
final class Raws {
    private Raws() {}
    static final class Shot { String id, taken; long row; int folder, file, turn = -1; boolean jpeg; String name() { return folder + "-" + (100000 + file + "").substring(1); } }
    private static final String G = "com.sony.scalar.graphics.", TAKEN = "content_created_utc_date_time";
    static long waitMs = 90000;

    static String card() throws Exception {
        String[] c = (String[]) Class.forName("com.sony.scalar.provider.AvindexStore").getMethod("getExternalMediaIds").invoke(null);
        if (c == null || c.length == 0) throw new IllegalStateException("no card in the camera's database");
        return c[0];
    }

    private static Cursor photos(ContentResolver cr, String card) throws Exception {
        Uri uri = (Uri) Class.forName("com.sony.scalar.provider.AvindexStore$Images$Media").getMethod("getContentUri", String.class).invoke(null, card);
        Cursor c = cr.query(uri, new String[] { "_data", "dcf_folder_number", "dcf_file_number", "exist_jpeg", "exist_raw", TAKEN, "_id" }, null, null, null);
        if (c == null) throw new IllegalStateException("the photo database did not answer");
        return c;
    }

    /** the highest photo number on the card, as folder * 100000 + file, or 0: a photo the camera has just saved */
    static int last(ContentResolver cr, String card) {
        int n = 0;
        try { Cursor c = photos(cr, card); try { while (c.moveToNext()) n = Math.max(n, c.getInt(1) * 100000 + c.getInt(2)); } finally { c.close(); } } catch (Throwable t) { return 0; }
        return n;
    }

    /** how far to turn the photo to the right to see it upright: 0, 90, 180 or 270. Sony's decoder gives it as the sensor saw it */
    static int turn(ContentResolver cr, String card, Shot s) {
        if (s.turn >= 0) return s.turn;
        int o; try { o = orientation(cr, card, s.row); } catch (Throwable t) { return 0; }
        return s.turn = o == 6 ? 90 : o == 3 ? 180 : o == 8 ? 270 : 0;
    }

    /** the photo's mark for turning: 1 level, 6, 3 or 8 for 90, 180 or 270 to the right; 0 if it has none */
    private static int orientation(ContentResolver cr, String card, long row) throws Exception {
        Class<?> m = Class.forName("com.sony.scalar.provider.AvindexStore$Images$Media"), info = Class.forName("com.sony.scalar.media.AvindexContentInfo");
        Object i = m.getMethod("getImageInfoFull", ContentResolver.class, Uri.class, long.class).invoke(null, cr, m.getMethod("getContentUri", String.class).invoke(null, card), row);
        return i == null ? 0 : (Integer) info.getMethod("getAttributeInt", String.class, int.class).invoke(i, "Orientation", 0);
    }

    /** Marks a JPEG the app has just saved, so that it is shown turned to the right by "turn" (90, 180, 270), with Sony's own function for
     *  Rotate: it adds a turn to the mark, 0, 1, 2 for 90, 180, 270. The picture itself stays as it is. Only a level photo without a RAW is
     *  touched, so never one of the camera's own pairs. True if done. */
    static boolean mark(ContentResolver cr, String card, int number, int turn, StringBuilder log) {
        try {
            long row = -1; int found = 0; Cursor c = photos(cr, card);
            try { while (c.moveToNext()) if (c.getInt(1) * 100000 + c.getInt(2) == number) { found++; if (c.getInt(3) != 0 && c.getInt(4) == 0) row = c.getLong(6); } } finally { c.close(); }
            int o = found == 1 && row >= 0 ? orientation(cr, card, row) : -1; log.append("mark ").append(number).append(": ").append(o);
            if (o != 1) { log.append(", left alone\n"); return false; }
            Class<?> m = Class.forName("com.sony.scalar.provider.AvindexStore$Images$Media");
            boolean ok = (Boolean) m.getMethod("rotateImage", ContentResolver.class, Uri.class, long.class, int.class).invoke(null, cr, m.getMethod("getContentUri", String.class).invoke(null, card), row, turn / 90 - 1);
            log.append(ok ? " -> " + orientation(cr, card, row) : ", refused").append('\n');
            return ok;
        } catch (Throwable t) { log.append(", ").append(t instanceof InvocationTargetException ? t.getCause() : t).append('\n'); return false; }
    }

    static Bitmap upright(Bitmap b, int turn) {
        if (b == null || turn == 0 || turn != 180 && b.getHeight() > b.getWidth()) return b;      /* already upright */
        Matrix m = new Matrix(); m.setRotate(turn);
        return Bitmap.createBitmap(b, 0, 0, b.getWidth(), b.getHeight(), m, true);
    }

    /** every shot with a RAW file, newest first */
    static List<Shot> list(ContentResolver cr, String card) throws Exception {
        Cursor c = photos(cr, card);
        List<Shot> out = new ArrayList<Shot>();
        try {
            while (c.moveToNext()) {
                Shot s = new Shot(); s.id = c.getString(0); s.folder = c.getInt(1); s.file = c.getInt(2); s.jpeg = c.getInt(3) != 0; s.taken = c.getString(5); s.row = c.getLong(6);
                if (c.getInt(4) == 0 || s.id == null || !s.id.startsWith("avindex://")) continue;
                int i = 0; while (i < out.size() && !newer(s, out.get(i))) i++;
                out.add(i, s);
            }
        } finally { c.close(); }
        return out;
    }

    private static boolean newer(Shot a, Shot b) {
        String x = a.taken == null ? "" : a.taken, y = b.taken == null ? "" : b.taken;
        if (x.length() != y.length()) return x.length() > y.length();
        int k = x.compareTo(y); if (k != 0) return k > 0;
        return a.folder != b.folder ? a.folder > b.folder : a.file > b.file;
    }

    /** the small picture the camera shows in playback, or null */
    static byte[] small(ContentResolver cr, String card, Shot s) {
        try {
            Class<?> m = Class.forName("com.sony.scalar.provider.AvindexStore$Images$Media");
            Uri uri = (Uri) m.getMethod("getContentUri", String.class).invoke(null, card);
            return (byte[]) m.getMethod("getScreennail", ContentResolver.class, Uri.class, long.class).invoke(null, cr, uri, s.row);
        } catch (Throwable t) { return null; }
    }

    /** the full-size picture, as the camera decodes it; release() it afterwards */
    static Object develop(String id) throws Exception {
        try {
            Class<?> o = Class.forName(G + "OptimizedImageFactory$Options"); Object opt = o.newInstance();
            o.getField("imageType").setInt(opt, o.getField("MAIN").getInt(null));
            Object im = Class.forName(G + "OptimizedImageFactory").getMethod("decodeImage", String.class, o).invoke(null, id, opt);
            if (im == null) throw new IllegalStateException("the camera gave no picture");
            if (!Boolean.TRUE.equals(call(im, "isValid"))) { release(im); throw new IllegalStateException("the camera gave an invalid picture"); }
            return im;
        } catch (InvocationTargetException e) { throw new Exception("decodeImage: " + e.getCause()); }
    }

    static int size(Object im, String what) throws Exception { return (Integer) call(im, what); }

    /** The picture small enough for the screen, by way of the camera's own JPEG maker; nothing is written to the card. Sony's function
     *  waits without a limit, so it gets a thread of its own. Null without an answer: then keep the picture. */
    static Bitmap screen(final Object im, final Object[] keep) throws Exception {
        final CountDownLatch done = new CountDownLatch(1); final Bitmap[] b = { null }; final Throwable[] bad = { null };
        Thread t = new Thread("screen") { public void run() {
            Object small = null;
            try {
                small = shrink(im); Object from = small == null ? im : small;
                Class<?> ex = Class.forName(G + "JpegExporter"), o = Class.forName(G + "JpegExporter$Options");
                Object opt = o.newInstance(); o.getField("quality").setInt(opt, o.getField("FINE").getInt(null)); keep[0] = ex.newInstance();
                InputStream in = (InputStream) ex.getMethod("encode", Class.forName(G + "OptimizedImage"), o).invoke(keep[0], from, opt);
                if (in == null) throw new IllegalStateException("the camera gave no preview");
                int n = 0;
                try {
                    n = in.available();
                    BitmapFactory.Options z = new BitmapFactory.Options(); z.inSampleSize = 1; int w = Math.max(size(from, "getWidth"), size(from, "getHeight"));
                    while (w / z.inSampleSize > 800) z.inSampleSize *= 2;
                    /* Android marks a stream before decoding, and Sony's stream then ends at the mark. So the marks go to a buffer in between */
                    b[0] = BitmapFactory.decodeStream(new BufferedInputStream(in, 16384), null, z);
                } finally { in.close(); }
                if (b[0] == null) throw new IllegalStateException("the preview could not be read (" + size(from, "getWidth") + " x " + size(from, "getHeight") + ", " + n + " bytes)");
            } catch (Throwable x) { bad[0] = x instanceof InvocationTargetException ? x.getCause() : x; }
            finally { release(keep[0]); release(small); done.countDown(); }
        } };
        t.setDaemon(true); t.start();
        if (!done.await(waitMs, TimeUnit.MILLISECONDS)) return null;
        if (bad[0] != null) throw new Exception("preview: " + bad[0]);
        return b[0];
    }

    /** a smaller copy from the camera's scaler, or null if it has none: only a matter of speed */
    private static Object shrink(Object im) {
        Object f = null, out = null;
        try {
            int w = size(im, "getWidth"), h = size(im, "getHeight"), m = Math.max(w, h);
            Class<?> t = Class.forName("com.sony.scalar.graphics.imagefilter.ScaleImageFilter"); f = t.newInstance();
            if (m <= 720 || !Boolean.TRUE.equals(call(f, "isSupported"))) return null;
            t.getMethod("setSource", Class.forName(G + "OptimizedImage"), boolean.class).invoke(f, im, false);
            t.getMethod("setDestSize", int.class, int.class).invoke(f, w * 720 / m & ~1, h * 720 / m & ~1);
            if (Boolean.TRUE.equals(call(f, "execute"))) out = call(f, "getOutput");
            if (out == im || out != null && !Boolean.TRUE.equals(call(out, "isValid"))) out = null;
            return out;
        } catch (Throwable x) { return null; }
        finally { release(f); }
    }

    /** Saves a new JPEG with the camera's exporter. The exporter calls back on the looper of the thread that made it, so it gets
     *  a thread of its own while this one waits. Returns its code (0 = fine), or null without an answer: then keep the picture. */
    static Integer save(final Object im, final String card, final Object[] keep) throws Exception {
        final CountDownLatch done = new CountDownLatch(1); final int[] code = { -1 }; final Throwable[] bad = { null };
        final Class<?> ex = Class.forName(G + "JpegExporter"), o = Class.forName(G + "JpegExporter$Options"), li = Class.forName(G + "JpegExporter$onExportEventListener");
        final Object opt = o.newInstance(); o.getField("quality").setInt(opt, o.getField("FINE").getInt(null));
        final Object cb = Proxy.newProxyInstance(li.getClassLoader(), new Class<?>[] { li }, new InvocationHandler() {
            public Object invoke(Object p, Method m, Object[] a) {
                String n = m.getName();
                if (n.equals("onExported")) { code[0] = (Integer) a[0]; done.countDown(); return null; }
                return n.equals("equals") ? (Object) (p == a[0]) : n.equals("hashCode") ? (Object) System.identityHashCode(p) : n.equals("toString") ? "A7 Film Boxes" : null;
            }
        });
        final Method encode = ex.getMethod("encode", Class.forName(G + "OptimizedImage"), String.class, o, li);
        HandlerThread t = new HandlerThread("export"); t.start(); keep[1] = cb;
        new Handler(t.getLooper()).post(new Runnable() { public void run() {
            try { keep[0] = ex.newInstance(); encode.invoke(keep[0], im, card, opt, cb); }
            catch (Throwable x) { bad[0] = x instanceof InvocationTargetException ? x.getCause() : x; done.countDown(); }
        } });
        if (!done.await(waitMs, TimeUnit.MILLISECONDS)) return null;      /* its thread stays: the answer may still come */
        release(keep[0]); t.quit();
        if (bad[0] != null) throw new Exception("encode: " + bad[0]);
        return code[0];
    }

    private static Object call(Object o, String m) throws Exception { return o.getClass().getMethod(m).invoke(o); }
    static void release(Object o) { if (o != null) try { call(o, "release"); } catch (Throwable t) { /* nothing more to do */ } }
}
