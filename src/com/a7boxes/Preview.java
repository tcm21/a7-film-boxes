package com.a7boxes;

import android.os.SystemClock;
import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;

/**
 * The looks on the live picture. The tool's "preview" runs as long as this does, and puts on whatever look stands in a file; so a look
 * needs no new command. The count in the file goes up every second: if it stands still the tool puts everything back by itself.
 */
final class Preview implements Runnable {
    interface Told {
        /** on the screen's thread: look n is on */
        void shown(Preview p, int n);
        /** the tool has ended without being asked. why: what it refused, or null */
        void over(Preview p, String why);
    }
    private static final int NONE = 98, END = 99, TRIES = 3;
    static int tryMs = 5000;
    private final BoxesActivity a;
    private final StringBuilder tale = new StringBuilder();
    private volatile int want = NONE, shown = -1;
    private volatile long asked;
    private volatile boolean over;
    private RandomAccessFile f;
    private int count;

    Preview(BoxesActivity b) { a = b; new Thread(this).start(); }

    void want(int n) { if (n != want) { asked = SystemClock.elapsedRealtime(); want = n; write(); } }

    /** a look has been asked for and is not on yet */
    boolean waiting() { return !over && want < NONE && shown != want; }

    /** what happened, for the report */
    String tale() { synchronized (tale) { return tale.toString(); } }
    private void tell(String s) { synchronized (tale) { if (tale.length() < 1500) tale.append(s); } }

    /** everything as before the preview; waits for that. false: the tool did not say so in time */
    boolean end(long ms) {
        want(END); long until = SystemClock.elapsedRealtime() + ms;
        try { while (!over && SystemClock.elapsedRealtime() < until) Thread.sleep(20); } catch (InterruptedException x) {}
        return over;
    }

    /* always the same length, so the tool never meets half a line; the look stands there twice to be sure */
    private synchronized void write() {
        if (f == null) return;
        String w = (want < 10 ? "0" : "") + want, c = Integer.toString(10000 + count).substring(1);
        try { f.seek(0); f.write((w + " " + c + " " + w + "\n").getBytes()); } catch (IOException x) { tell(" not written: " + x.getMessage()); }
    }

    public void run() {
        String why = null;
        try { why = work(); } catch (Throwable t) { why = "The preview failed: " + t; }
        synchronized (this) { try { if (f != null) f.close(); } catch (IOException x) {} f = null; }
        tell(why == null ? " ended" + took() : " ended: " + why); final boolean self = want != END; final String w = why; over = true;
        if (self || w != null) a.runOnUiThread(new Runnable() { public void run() { a.over(Preview.this, w); } });
    }

    private String took() { return " in " + (SystemClock.elapsedRealtime() - asked) + " ms;"; }

    private String work() throws Exception {
        System.loadLibrary("a7bridge");
        File exe = a.prepare(), dir = a.getFilesDir(), res = null; String id = "r" + Long.toString(System.nanoTime(), 36); File go = new File(dir, id + "go");
        synchronized (this) { f = new RandomAccessFile(go, "rw"); } write(); go.setReadable(true, false);
        File[] all = new File[TRIES]; long begun = SystemClock.elapsedRealtime(), beat = begun, sent = 0; int n = 0, seen = 0;
        for (;;) {
            long now = SystemClock.elapsedRealtime();
            if (now - beat >= 1000) { beat = now; count = (count + 1) % 10000; write(); }
            /* the shell may drop a command, so ask again. All share one file name, and the tool lets only one of them work */
            if (res == null && (n == 0 || now - sent > tryMs)) {
                if (n == TRIES || n > 0 && want == END) return want == END ? null : "The camera's shell did not answer, so looks cannot be shown in the picture.";
                all[n] = new File(dir, id + n); BoxesActivity.send(exe, "preview '/android" + go.getAbsolutePath() + "'", all[n]); n++; sent = now;
            }
            for (int i = 0; i < n && res == null; i++) {
                String t = BoxesActivity.read(all[i]);
                if (t.contains("PREVIEW READY")) { res = all[i]; tell(" ready in " + (now - begun) + " ms;"); }
                else if (BoxesActivity.ended(t) && !t.contains("already started")) return want == END && !t.contains("= FAIL") ? null : fail(t);
            }
            if (res != null) {
                String t = BoxesActivity.read(res); String[] l = t.substring(0, t.lastIndexOf('\n') + 1).split("\n");
                for (; seen < l.length; seen++) {
                    boolean ok = l[seen].startsWith("= SHOWS "), not = l[seen].startsWith("= NOT "); if (!ok && !not) continue;
                    String[] w = l[seen].split(" "); final int k = Integer.parseInt(w[2]);
                    if (k == want) tell(" " + k + (ok ? "" : " NOT") + took()); shown = k;
                    if (ok) a.runOnUiThread(new Runnable() { public void run() { a.shown(Preview.this, k); } });
                }
                if (BoxesActivity.ended(t)) { for (int i = 0; i < l.length; i++) if (l[i].startsWith("  ")) tell(l[i].substring(1) + ";"); return fail(t); }
            }
            Thread.sleep(50);
        }
    }

    /** what the tool refused or could not put back, or null */
    private static String fail(String t) {
        String[] l = t.split("\n"); for (int i = 0; i < l.length; i++) if (l[i].startsWith("= FAIL")) { String s = l[i].substring(6).trim(); return Character.toUpperCase(s.charAt(0)) + s.substring(1); }
        return null;
    }
}
