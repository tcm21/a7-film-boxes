package com.a7boxes;

import android.content.SharedPreferences;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.os.Environment;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.SystemClock;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.util.List;

/**
 * "Develop a RAW": the menus over a RAW photo from the card. "Photo" opens the list of photos with thumbnails (Thumbs); the photo itself is only
 * read once one is taken, so the list stays quick. "Look" opens the list of looks: centre there develops
 * the photo and shows the result. "Save as JPEG" saves exactly that picture. Another look or photo, or MENU, drops it. The RAW stays as it is.
 * The tool in the camera (a7boxes raw) puts the look on, and puts everything back as soon as the picture is developed, or by itself
 * after a minute. For a RAW & JPEG photo (a7boxes pair) it also makes Sony's player take the RAW, see RAW-JPEG.md. Nothing has to be installed in the boxes for this.
 */
final class RawPage {
    static int tryMs = 15000;
    private static final int PHOTO = 0, LOOK = 1, SAVE = 2;
    private final BoxesActivity a;
    private final MenuView v;
    private final HandlerThread thread = new HandlerThread("raw");
    private final Handler work;
    private List<Raws.Shot> shots;
    private String[] names = {}, kinds = {};
    private Thumbs thumbs;
    private String card;
    private int look;                                         /* the last one developed with */
    private volatile int at, done = -1;                       /* the photo; the look it is shown with, or -1 for the small picture in the RAW */
    private volatile boolean busy = true, gone;
    private Object ready;                                     /* the developed picture on the screen, not saved yet; for the work thread */
    private volatile boolean showing;                         /* there is one */
    private Object[] kept;                                    /* a picture the camera may still be saving */

    RawPage(BoxesActivity a, MenuView v) {
        this.a = a; this.v = v;
        look = 1; String c = a.getSharedPreferences("looks", 0).getString("raw", "");
        for (int i = 0; i < Looks.CODES.length; i++) if (Looks.CODES[i].equals(c)) look = i;
        v.dark = true; v.photo = null; v.row = PHOTO; v.news = Lang.t("reading_list"); paint();
        thread.start(); work = new Handler(thread.getLooper());
        work.post(new Runnable() { public void run() { list(); } });
    }

    boolean busy() { return busy; }

    /** left or, with leave, MENU: closes the list, then drops a picture that is not saved, then leaves. True if the page is closed. */
    boolean back(boolean leave) {
        if (busy) return false;
        if (v.list != null) { v.list = null; v.pictures = null; if (v.row == PHOTO) paint(); if (v.row == LOOK && showing) { v.row = SAVE; v.news = Lang.t("centre_saves"); } }
        else if (!leave) return false;
        else if (showing) { drop(); v.news = Lang.t("not_saved"); paint(); preview(); }
        else {
            SharedPreferences.Editor p = a.getSharedPreferences("looks", 0).edit(); p.putString("raw", Looks.CODES[look]); p.commit();
            close(); return true;
        }
        return false;
    }

    /** lets everything go, after any work still under way */
    void close() { gone = true; if (thumbs != null) thumbs.end(); work.post(new Runnable() { public void run() { free(); thread.quit(); } }); }

    private void free() { Raws.release(ready); ready = null; }
    private void drop() { done = -1; if (!showing) return; showing = false; work.post(new Runnable() { public void run() { free(); } }); }

    /** right or centre in the sidebar */
    void press(boolean centre) {
        if (busy || none()) return;
        if (v.row == PHOTO) { v.list = names; v.kinds = kinds; v.pictures = pictures; v.at = at; v.tick = -1; }
        else if (v.row == LOOK) { v.list = Lang.looks(); v.at = done >= 0 ? done : look; v.tick = done; v.news = Lang.t("centre_develops"); }
        else if (!centre) return;
        else if (showing) go(true);
        else v.news = Lang.t(done >= 0 ? "saved_already" : "look_first");
        v.invalidate();
    }

    /** centre in the list */
    void take() {
        if (v.pictures != null) {
            v.list = null; v.pictures = null; v.row = LOOK;
            if (v.at != at) { drop(); at = v.at; preview(); }
            about(); paint();
        }
        else if (v.at == done) { v.news = showing ? Lang.t("how_save") : Lang.t("saved_already"); v.invalidate(); }
        else { look = v.at; go(false); }
    }


    /** how developing or saving went. What to do next depends on this, never on the words */
    private static final class Result {
        final Say say = new Say();
        boolean saved, act;                                   /* the JPEG is there; the owner has to do something */
        IOException lost;                                     /* why there is no report on the card */
    }

    /** develops and shows, or saves what is shown */
    private void go(final boolean save) {
        busy = true; a.sleep(false); final Raws.Shot s = shots.get(at); final int n = save ? done : look;
        v.news = save ? Lang.t("saving") : Lang.t("developing", Lang.look(n)); v.invalidate();
        work.post(new Runnable() { public void run() {
            final Bitmap[] b = { null }; Result r;
            try { r = save ? save(s, n) : make(s, n, b); } catch (Throwable t) { r = new Result(); r.say.add("failed", t); }
            b[0] = v.fit(b[0]); final Result m = r;
            a.runOnUiThread(new Runnable() { public void run() {
                busy = false; a.sleep(true); if (gone) return;
                boolean saved = save && m.saved; showing = b[0] != null; done = showing || saved ? n : -1;
                if (showing) v.photo = b[0];
                v.news = saved ? m.say.toString() : showing ? Lang.look(n) + "\n" + Lang.t("how_save") + (m.lost != null ? "\n" + Lang.t("no_raw_report", Say.why(m.lost)) : "") : Lang.t(save ? "not_saved" : "not_developed");
                if (!saved && (!showing || m.act)) v.alert = m.say.toString();
                if (v.list != null && v.pictures == null) v.tick = done;
                paint(); if (done < 0) preview();
            } });
        } });
    }

    private boolean none() { return shots == null || shots.isEmpty(); }

    private void about() { Raws.Shot s = shots.get(at); v.news = Lang.t("about_photo", s.name(), kind(s)); }

    private static String kind(Raws.Shot s) { return Lang.t(s.jpeg ? "kind_both" : "kind_raw"); }

    private void paint() {
        boolean no = none();
        v.rows = new String[] { no ? Lang.t("photo") : shots.get(at).name(), Lang.t("look"), Lang.t("save") };
        v.subs = new String[] { no ? "" : Lang.t("photo_of", at + 1, shots.size()), no ? "" : done < 0 ? Lang.t("row_choose") : Lang.look(done), no ? "" : Lang.t(showing ? "row_not_saved" : done < 0 ? "row_look_first" : "row_saved") };
        v.invalidate();
    }

    private void list() {
        String e = null;
        try { card = Raws.card(); shots = Raws.list(a.getContentResolver(), card); if (shots.isEmpty()) e = Lang.t("no_raws"); }
        catch (Throwable t) { e = Lang.t("list_failed", t); }
        final String m = e; final String[] l = new String[none() ? 0 : shots.size()]; for (int i = 0; i < l.length; i++) l[i] = shots.get(i).name();
        final String[] d = new String[l.length]; for (int i = 0; i < l.length; i++) d[i] = kind(shots.get(i));
        a.runOnUiThread(new Runnable() { public void run() { busy = false; if (gone) return; names = l; kinds = d; if (l.length > 0) thumbs(); if (m != null) { v.news = m; v.invalidate(); return; } about(); paint(); preview(); } });
    }

    private final MenuView.Pictures pictures = new MenuView.Pictures() {
        public Bitmap get(int i) { return thumbs.get(i); }
        public void see(int from, int n) { thumbs.see(from, n); }
    };

    private void thumbs() {
        final Runnable draw = new Runnable() { public void run() { if (!gone && v.pictures != null) v.invalidate(); } };
        thumbs = new Thumbs(Environment.getExternalStorageDirectory(), shots) {
            void came() { a.runOnUiThread(draw); }
            Bitmap other(Raws.Shot s) { return small(s, 240); }
        };
        thumbs.start();
    }

    /** the small picture that is in the RAW. The thumbnail stands in until it is there */
    private void preview() {
        final int k = at; v.photo = thumbs.get(k); v.invalidate();
        work.post(new Runnable() { public void run() {
            if (k != at || gone || done >= 0) return;                    /* already further on */
            Bitmap m = null; try { m = v.fit(small(shots.get(k), 900)); } catch (Throwable t) { /* none, then */ }
            final Bitmap p = m;
            a.runOnUiThread(new Runnable() { public void run() { if (k == at && !gone && done < 0) { if (p != null) v.photo = p; v.invalidate(); } } });
        } });
    }

    private Bitmap small(Raws.Shot s, int most) {
        byte[] b = Raws.small(a.getContentResolver(), card, s); if (b == null) return null;
        BitmapFactory.Options o = new BitmapFactory.Options(); o.inJustDecodeBounds = true; BitmapFactory.decodeByteArray(b, 0, b.length, o);
        int z = 1; while (o.outWidth / z > most) z *= 2;
        o.inJustDecodeBounds = false; o.inSampleSize = z;
        return Raws.upright(BitmapFactory.decodeByteArray(b, 0, b.length, o), Raws.turn(a.getContentResolver(), card, s));
    }

    /** develops; b[0] is what to show, and then the picture stays in "ready" */
    private Result make(Raws.Shot s, int n, Bitmap[] b) {
        StringBuilder log = new StringBuilder("== " + s.name() + (s.jpeg ? " RAW+JPEG, " : " RAW, ") + Looks.NAMES[n] + "\n");
        Object im = null; Result r = new Result(); free(); String[] report = new String[1];
        try {
            long t = SystemClock.elapsedRealtime();
            try { im = develop(s, n, report); } finally { if (report[0] != null) log.append(report[0]); }
            int w = Raws.size(im, "getWidth"), h = Raws.size(im, "getHeight"); log.append(w + " x " + h + ", " + (SystemClock.elapsedRealtime() - t) + " ms\n");
            if (Math.max(w, h) < 3000) r.say.add("small_only", w, h);
            else {
                t = SystemClock.elapsedRealtime(); Object[] k = new Object[2]; int turn = Raws.turn(a.getContentResolver(), card, s);
                b[0] = Raws.upright(Raws.screen(im, k), turn); log.append("preview " + (SystemClock.elapsedRealtime() - t) + " ms, turned " + turn + "\n");
                if (b[0] == null) { k[1] = im; kept = k; im = null; r.say.add("no_answer"); }
                else { ready = im; im = null; r.say.add("not_saved_yet"); }
            }
            if (!stuck(report[0]) && !report[0].contains("OK    the camera is as before")) { r.act = true; r.say.add("look_wrong"); }
        } catch (Throwable t) { r = new Result(); r.say.add("not_developed_why", Say.why(t)); }
        finally { Raws.release(im); }
        if (stuck(report[0])) { r.act = true; r.say.add("raw_first"); }
        return note(log, r);
    }

    private static boolean stuck(String report) { return report != null && report.contains("still takes the RAW first"); }

    /** saves the picture on the screen */
    private Result save(Raws.Shot s, int n) {
        StringBuilder log = new StringBuilder("== save " + s.name() + ", " + Looks.NAMES[n] + "\n"); Result r = new Result();
        try {
            int last = Raws.last(a.getContentResolver(), card); Object[] k = new Object[3]; Integer c = Raws.save(ready, card, k);
            if (c == null) { k[2] = ready; ready = null; kept = k; r.say.add("save_silent"); }
            else if (c == 0) {
                int now = Raws.last(a.getContentResolver(), card), turn = Raws.turn(a.getContentResolver(), card, s); boolean known = last > 0 && now > last;
                boolean lies = turn != 0 && !(known && Raws.mark(a.getContentResolver(), card, now, turn, log)); r.saved = true;
                if (known) r.say.add("saved_as", s.name(), Say.look(n), now / 100000 + "-" + ("" + (100000 + now % 100000)).substring(1)); else r.say.add("saved_new", s.name(), Say.look(n));
                if (lies) r.say.add("on_side");
            }
            else r.say.add("save_code", c);
        } catch (Throwable t) { r = new Result(); r.say.add("not_saved_why", Say.why(t)); }
        finally { free(); }
        return note(log, r);
    }

    /** the report is in English, whatever the screen says */
    private static Result note(StringBuilder log, Result r) {
        try { write(log.append(r.say.in(Lang.EN)).append('\n').toString()); } catch (IOException x) { r.lost = x; r.say.add("no_raw_report", Say.why(x)); } return r;
    }

    /** The picture with look n. report[0] is the tool's. */
    private Object develop(Raws.Shot s, int n, String[] report) throws Exception {
        System.loadLibrary("a7bridge");
        File exe = a.prepare(), dir = a.getFilesDir(), res = null; String id = "r" + Long.toString(System.nanoTime(), 36), last = "";
        File go = new File(dir, id + "go"); File[] all = new File[4]; Object im = null;
        try {
            /* The shell may drop a command, so ask again. All tries share one file name, and the tool lets only one of them work. */
            for (int i = 0; i < all.length && res == null; i++) {
                all[i] = new File(dir, id + i); BoxesActivity.send(exe, (s.jpeg ? "pair " : "raw ") + n + " '/android" + go.getAbsolutePath() + "'", all[i]);
                long until = SystemClock.elapsedRealtime() + tryMs;
                while (res == null && SystemClock.elapsedRealtime() < until) {
                    for (int k = 0; k <= i && res == null; k++) {
                        String t = BoxesActivity.read(all[k]);
                        if (t.contains("= RAW READY") && !BoxesActivity.ended(t)) res = all[k];
                        else if (BoxesActivity.ended(t) && !t.contains("already started")) { report[0] = t; throw new IOException(reason(t)); }
                    }
                    if (res == null) Thread.sleep(50);
                }
            }
            if (res == null) throw new IOException("the camera's shell did not answer");
            im = Raws.develop(s.id);
        } finally { new FileOutputStream(go).close(); }       /* the tool puts everything back now */
        long until = SystemClock.elapsedRealtime() + 15000;
        do { last = BoxesActivity.read(res); if (BoxesActivity.ended(last)) break; Thread.sleep(50); } while (SystemClock.elapsedRealtime() < until);
        report[0] = last;
        if (last.contains("did not say")) { Raws.release(im); throw new IOException("it took too long, so the look may be missing. Nothing saved."); }
        return im;
    }

    private static String reason(String t) {
        String[] l = t.split("\n"); for (int i = 0; i < l.length; i++) if (l[i].startsWith("= FAIL")) return l[i].substring(6).trim();
        return "the tool stopped";
    }

    private static void write(String s) throws IOException {
        File d = new File(Environment.getExternalStorageDirectory(), "A7BOXES");
        if (!d.isDirectory() && !d.mkdirs()) throw new IOException("cannot make the folder");
        FileOutputStream o = new FileOutputStream(new File(d, "RAW.TXT"), true);
        try { o.write(s.getBytes("ISO-8859-1")); o.getFD().sync(); } finally { o.close(); }
    }
}
