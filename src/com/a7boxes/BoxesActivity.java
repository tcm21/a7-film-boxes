package com.a7boxes;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.os.Bundle;
import android.os.Environment;
import android.os.SystemClock;
import android.util.DisplayMetrics;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.Locale;
import java.util.TreeMap;

/**
 * Puts film looks into Creative Style's Style Boxes 1 to 6, checks them and takes them out. Opening the app only reads; every
 * report is saved to the card as A7BOXES/LOGnn.TXT.
 * The menus lie over the live picture (LiveView, MenuView). "Choose looks" sets the look for each box. The choice is kept in the app's own
 * settings, so it is still there after a battery change; the camera gets it with "Install", the last row there. Installing also sets the
 * boxes to Standard with the look's sharpness. "Develop a RAW" (RawPage) has the same menus over the photo.
 * Film grain (Grain) comes with the looks if the row "Grain" says so. It has a tool of its own, which runs after the one for the looks on installing
 * and before it on removing; if only the grain fails, the looks stay.
 * The live picture is let go before the tool runs, so the tool meets the camera as it did before there was a live picture. Only the
 * tool's "preview" (Preview) needs it: that puts the looks on it while "Choose looks" is open, and has always ended before anything else runs.
 */
public class BoxesActivity extends Activity implements LiveView.Said, Preview.Told {
    static native void nativeExec(String command) throws IOException;
    private static final int UP = 103, DOWN = 108, HALF = 516, SHUTTER = 518, AEL = 532, MENU = 514, MENU2 = 229, LEFT = 105, RIGHT = 106, ENTER = 232,
            WHEEL_CW = 522, WHEEL_CCW = 523, DIAL_CW = 525, DIAL_CCW = 526, DIAL2_CW = 528, DIAL2_CCW = 529,
            RING_CW = 635, RING_CCW = 634;      /* what the ILCE-7 sends; the numbers above it are other models' */
    static final String END = "A7EXIT=";
    private static final int CHOOSE = 0, RAW = 1, GRAIN = 2, CHECK = 3, REMOVE = 4, QUIT = 5;
    private static final String[] ITEMS = { "choose", "raw", "grain", "check", "remove", "quit" }, FIRST = { "portra400", "reggieportra", "gold200", "nineties", "tealorange", "none" };
    private static final int BOXES = 6;
    private final int[] look = new int[BOXES];
    /** what the last report said is in the camera: a look for each box, or null if that is not known */
    private int[] inside;
    private boolean repair;                   /* installed, but a name, the toning or a box's own setting is not right */
    private boolean choosing, resumed;        /* the page with the boxes; the app is in front */
    private int sel;                          /* the row on the start page */
    private RawPage raw;                      /* the page "Develop a RAW" while it is open */
    private MenuView v;
    private final Grain grain = new Grain();
    private LiveView live;
    private volatile boolean busy;
    private Preview pre, ending;              /* the looks on the live picture; one that is being ended */
    private String noShow;                    /* why there is none, or null */
    private String[] inUse, base;             /* the style in use, read before the camera is opened, or null if it is Standard; the one to go back to after the preview, or null */
    private boolean lookOn = true;            /* a box's look is on, or that is not known: then the style is left alone */
    private boolean stale;                    /* the app was away: what is known of the camera may be old */
    private boolean remind, leaving;          /* installed, and no box picked since; the reminder of that is shown, then the app closes */
    private long lastKey = SystemClock.elapsedRealtime();
    private String android = "", menu;         /* the language as the camera tells its apps, and as the tool found it, or null */
    private int first;                        /* the one the app started in */
    private final StringBuilder tales = new StringBuilder();
    private final TreeMap<Integer, Integer> keys = new TreeMap<Integer, Integer>();     /* for SCREEN.TXT */

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        int all = ViewGroup.LayoutParams.FILL_PARENT;
        FrameLayout f = new FrameLayout(this);
        live = new LiveView(f, this); v = new MenuView(this);
        f.addView(v, new FrameLayout.LayoutParams(all, all));
        setContentView(f);
        SharedPreferences p = getSharedPreferences("looks", MODE_PRIVATE);
        Locale l = getResources().getConfiguration().locale; if (l != null) android = l.getLanguage() + "_" + l.getCountry();
        Lang.on = first = Lang.first(android, p.getString("language", ""));
        for (int i = 0; i < BOXES; i++) look[i] = Math.max(0, number(p.getString("box" + (i + 1), FIRST[i])));
        grain.wanted = !p.getString("grain", "on").equals("off");
        start("status");
    }

    @Override protected void onResume() { super.onResume(); resumed = true; sleep(!busy); picture(); }

    /**
     * The camera's own power save. An app has to say that it may come, as Sony's apps do on each of their screens. It made no
     * difference: the camera stays awake after any app, also Sony's Application List (see README.md, Power save). Not while the camera is being changed or a photo is developed.
     */
    void sleep(boolean may) {
        try { Intent i = new Intent("com.android.server.DAConnectionManagerService.apo"); i.putExtra("apo_info", may ? "APO/NORMAL" : "APO/NO"); sendBroadcast(i); }
        catch (Throwable t) { tales.append("\n  power save: ").append(t); }
    }

    @Override protected void onPause() {
        resumed = false; stale = true; Preview p = pre != null ? pre : ending;
        if (p != null) { pre = ending = null; p.end(1500); tales.append("\n  preview:").append(p.tale()); restyle(); }
        live.close(); sleep(true); v.bare = false; if (choosing) keep(); notes(); super.onPause();
    }

    @Override protected void onDestroy() { if (raw != null) raw.close(); super.onDestroy(); }

    /** the live picture, whenever nothing else needs the camera */
    private void picture() {
        if (!resumed || busy || raw != null || live.isOpen()) return;
        if (stale) { stale = false; start("recheck"); return; }           /* comes back here */
        try { inUse = BoxSettings.base(); } catch (Throwable t) { inUse = null; /* the library is not there: Check says so */ }
        live.open();
    }

    public void live(String problem) { if (problem == null) { noShow = null; sleep(true); begin(); } else { v.news = Lang.t("no_live"); v.invalidate(); } }

    /**
     * the preview starts when the page is open and the picture is there; it changes nothing before the first look is asked for. The looks are
     * made for Standard, so another style gives way to it. Not while a box's look is on: that one runs on Standard anyway, and setting
     * the style might take the look off.
     */
    private void begin() {
        if (!choosing || busy || pre != null || noShow != null || !live.on()) return;
        if (!lookOn && base == null && (base = inUse) != null && !live.style(new String[] { "standard", "0", "0", "0" }).startsWith("ok")) restyle();
        pre = new Preview(this); if (v.list != null) pre.want(look[v.row]);
    }

    private void restyle() { if (base != null) live.style(base); base = null; }

    /** ends the preview, if there is one, then goes on. The style comes last: the camera cannot set its own colours before the tool has let go */
    private void stop(final Runnable then) {
        if (pre == null) { then.run(); return; }
        final Preview p = ending = pre; pre = null; busy = true;
        new Thread(new Runnable() { public void run() {
            final boolean ok = p.end(10000);
            runOnUiThread(new Runnable() { public void run() {
                if (ending == p) { ending = null; tales.append("\n  preview:").append(p.tale()); }
                busy = false; restyle();
                if (!ok) v.alert = Lang.t("preview_silent");
                then.run(); v.invalidate(); picture();
            } });
        } }).start();
    }

    public void shown(Preview p, int n) {
        if (p != pre || v.list == null || n != look[v.row]) return;
        about(n); if (n == 0) more("as_standard");
        v.invalidate();
    }

    public void over(Preview p, String why) {
        if (p != pre) { if (why != null && ending == p) v.alert = Lang.line(why); return; }
        pre = null; tales.append("\n  preview:").append(p.tale()); restyle(); noShow = why; if (why != null) v.alert = Lang.line(why); else v.news = Lang.t("preview_ended"); v.invalidate();
    }

    /** the box's look, on the picture if there is a preview */
    private void show(int n) {
        begin(); about(n);
        if (pre != null) { pre.want(n); if (pre.waiting()) more("putting"); }
        else more("not_shown");
    }

    /** one more line of news */
    private void more(String key) { v.news += "\n" + Lang.t(key); }

    private static int number(String code) { for (int i = 0; i < Looks.CODES.length; i++) if (Looks.CODES[i].equals(code)) return i; return -1; }

    private static String sharp(int v) { return v > 0 ? "+" + v : Integer.toString(v); }

    private int changes() { int n = 0; for (int i = 0; inside != null && i < BOXES; i++) if (inside[i] != look[i]) n++; return n; }

    private boolean none() { for (int i = 0; inside != null && i < BOXES; i++) if (inside[i] > 0) return false; return true; }

    /** a text about n changes: one is said differently from more */
    private static String many(String key, int n) { return n == 1 ? Lang.t(key + "_1") : Lang.t(key + "_n", n); }

    /** what is in the camera, in a few words */
    private String state() {
        if (inside == null) return Lang.t("unknown");
        if (none()) return Lang.t("not_installed");
        return changes() > 0 ? many("waiting", changes()) : Lang.t(repair || grain.old ? "needed" : !grain.gap() ? "installed" : grain.wanted ? "grain_missing" : "grain_left");
    }

    private void paint() {
        if (choosing) {
            String[] r = new String[BOXES + 1], s = new String[BOXES + 1];
            for (int i = 0; i < BOXES; i++) { r[i] = Lang.t("box", i + 1) + (inside != null && !none() && inside[i] != look[i] ? " *" : ""); s[i] = Lang.look(look[i]); }
            r[BOXES] = Lang.t("install"); s[BOXES] = none() ? Lang.t("row_not_yet") : changes() > 0 ? many("row_change", changes()) : Lang.t(repair || grain.gap() ? "row_needed" : "row_installed");
            v.rows = r; v.subs = s;
        } else {
            String[] r = new String[ITEMS.length]; for (int i = 0; i < r.length; i++) r[i] = Lang.t(ITEMS[i]);
            v.rows = r; v.subs = new String[] { "", "", Lang.t(grain.wanted ? "row_with_looks" : "row_off"), "", "", "" }; v.row = sel;
        }
        v.invalidate();
    }

    @Override public boolean dispatchKeyEvent(KeyEvent e) {
        int sc = e.getScanCode();
        boolean any = e.getAction() == KeyEvent.ACTION_DOWN, down = any && e.getRepeatCount() == 0;
        lastKey = SystemClock.elapsedRealtime(); if (down) keys.put(sc, keys.containsKey(sc) ? keys.get(sc) + 1 : 1);
        int t = turn(sc); boolean up = sc == UP || t < 0, dn = sc == DOWN || t > 0;
        if (sc == HALF) { v.bare = any; v.invalidate(); if (raw == null && (down || !any)) live.focus(any); return true; }
        if (sc == SHUTTER || sc == AEL) return true;
        if (sc == MENU || sc == MENU2) {
            /* do not leave while the camera's memory is being changed */
            if (!any && !busy && (raw == null || !raw.busy())) { if (v.alert != null) seen(); else back(true); }
            return true;
        }
        if (!up && !dn && sc != LEFT && sc != RIGHT && sc != ENTER) return super.dispatchKeyEvent(e);
        if (busy || !any || raw != null && raw.busy()) return true;
        if (v.alert != null) { if (down && sc == ENTER) seen(); }
        else if (up || dn) move(up ? -1 : 1, down);
        else if (!down) return true;
        else if (sc == LEFT) back(false);
        else if (v.text != null) { if (sc == ENTER) back(false); }
        else if (v.list != null) { if (sc == ENTER) { if (raw != null) raw.take(); else take(); } }
        else if (raw != null) raw.press(sc == ENTER);
        else press(sc == ENTER);
        return true;
    }

    /** a turn of a dial: 1 clockwise, -1 back, 0 for another key. Models number their dials differently, so all are taken */
    private static int turn(int sc) {
        return sc == RING_CW || sc == WHEEL_CW || sc == DIAL_CW || sc == DIAL2_CW ? 1 : sc == RING_CCW || sc == WHEEL_CCW || sc == DIAL_CCW || sc == DIAL2_CCW ? -1 : 0;
    }

    /** once: the first press; a key held down stops at the ends instead of going round */
    private void move(int d, boolean once) {
        if (v.text != null) { if (d < 0 || v.more()) v.top = Math.max(0, v.top + 3 * d); }
        else if (v.list != null) v.at = step(v.at, d, v.list.length, once);
        else { v.row = step(v.row, d, v.rows.length, once); if (!choosing && raw == null) sel = v.row; }
        v.invalidate();
    }

    private static int step(int at, int d, int n, boolean round) { int k = at + d; return k >= 0 && k < n ? k : round ? (k + n) % n : at; }

    /** the panel has been read */
    private void seen() { v.alert = null; v.invalidate(); if (leaving) finish(); }

    /** after installing no look is on until a box is picked, and that is easily forgotten */
    private void quit() {
        if (!remind) { finish(); return; }
        remind = false; leaving = true; v.alert = Lang.t("remind"); v.invalidate();
    }

    /** one level back; leave: MENU, which also closes a page */
    private void back(boolean leave) {
        if (v.text != null) { v.text = null; v.top = 0; }
        else if (raw != null) { if (raw.back(leave)) { raw = null; v.photo = null; v.pictures = null; v.dark = v.bare = false; v.news = state(); paint(); picture(); } }
        else if (v.list != null) v.list = null;
        else if (!leave) return;
        else if (choosing) { keep(); choosing = false; v.news = changes() == 0 ? remind ? Lang.t("done") : state() : none() ? Lang.t("kept_none") : many("kept", changes()); paint();
            stop(new Runnable() { public void run() {} }); }
        else { quit(); return; }
        v.invalidate();
    }

    /** right or centre in the sidebar */
    private void press(boolean centre) {
        if (choosing) {
            if (v.row < BOXES) { v.list = Lang.looks(); v.at = v.tick = look[v.row]; show(v.at); v.invalidate(); }
            else if (centre) {
                if (changes() == 0 && !none() && !repair && !grain.gap()) { v.news = Lang.t("already"); v.invalidate(); } else install();
            }
        }
        else if (sel == CHOOSE) { choosing = true; v.row = 0; v.news = state(); noShow = null; paint(); begin(); }
        else if (!centre) return;
        else if (sel == RAW) { live.close(); raw = new RawPage(this, v); }
        else if (sel == GRAIN) grain();
        else if (sel == CHECK) start("status show");
        else if (sel == REMOVE) start("remove");
        else quit();
    }

    /** centre in the list of looks: that box gets the look */
    private void take() { look[v.row] = v.tick = v.at; keep(); show(v.at); paint(); }

    private void about(int n) {
        v.news = n == 0 ? Lang.t("about_own", v.row + 1, Lang.look(n)) : grain.wanted ? Lang.t("about_grain", v.row + 1, Lang.look(n), sharp(Looks.SHARP[n]), Lang.t(Grain.name(n))) : Lang.t("about", v.row + 1, Lang.look(n), sharp(Looks.SHARP[n]));
    }

    /** the choice is kept for next time */
    private void keep() {
        SharedPreferences.Editor p = getSharedPreferences("looks", MODE_PRIVATE).edit();
        for (int i = 0; i < BOXES; i++) p.putString("box" + (i + 1), Looks.CODES[look[i]]);
        p.putString("grain", grain.wanted ? "on" : "off");
        if (!p.commit()) v.news = Lang.t("not_kept");
    }

    /** centre on the row Grain: the other choice, and at once in the camera if the looks are there */
    private void grain() {
        grain.wanted = !grain.wanted; keep();
        if (none() || inside == null) { v.news = Lang.t(grain.wanted ? "grain_later" : "grain_off"); paint(); } else start("grain");
    }

    private void install() {
        boolean any = false; for (int i = 0; i < BOXES; i++) any |= look[i] > 0;
        if (!any) { v.news = Lang.t("no_look"); v.invalidate(); return; }
        StringBuilder s = new StringBuilder("install ");
        for (int i = 0; i < BOXES; i++) s.append(i > 0 ? "," : "").append(look[i]);
        start(s.toString());
    }

    /** cmd: for the tool; "status show" also opens the report */
    private void start(final String cmd) {
        if (pre != null) { v.news = Lang.t("preview_ending"); v.invalidate(); stop(new Runnable() { public void run() { start(cmd); } }); return; }
        busy = true; live.close(); sleep(false);
        final boolean show = cmd.endsWith(" show"), put = cmd.startsWith("install"), only = cmd.equals("grain"), with = grain.wanted; final String c = show ? "status" : cmd;
        v.news = put ? !none() && changes() > 0 ? many("installing", changes()) : Lang.t("installing") : Lang.t(c.equals("remove") ? "removing" : !only ? "checking" : with ? "grain_turning_on" : "grain_turning_off"); paint();
        final int[] want = look.clone();
        new Thread(new Runnable() { public void run() {
            String t = "", g = ""; Say where = new Say(), bad = null; boolean lost = false;
            try {
                System.loadLibrary("a7bridge");
                if (only || c.equals("remove")) g = Grain.run(BoxesActivity.this, only ? with ? "looks" : "plain" : "remove");
                if (!only) t = exec(getFilesDir(), prepare(), c);
                if (put && t.contains(END + "0")) tell("setting_boxes");
                if (!only) t += put && t.contains(END + "0") ? BoxSettings.set(want) + BoxSettings.show(want) : BoxSettings.show(want);
                if (put && t.contains(END + "0")) { tell("setting_grain"); g = Grain.run(BoxesActivity.this, with ? "looks" : "plain"); }
                else if (g.length() == 0) g = Grain.run(BoxesActivity.this, "status");
                try { where = new Say("report_at", save(t + "\n== grain\n" + g)); }
                catch (IOException x) { lost = true; where = new Say("report_not", Say.why(x)); }
            } catch (Throwable x) { t = ""; bad = new Say("failed_cmd", x, c); }
            final String full = t, more = g; final Say w = where, b = bad; final boolean no = lost;
            runOnUiThread(new Runnable() { public void run() { done(c, show, full, more, w, no, b); } });
        } }).start();
    }

    /** news while the tools run */
    private void tell(final String key) { runOnUiThread(new Runnable() { public void run() { v.news = Lang.t(key); v.invalidate(); } }); }

    /** back on the screen's thread: the reports of both tools are read, and the live picture comes back. where: on the card, or, if lost, why it is not there */
    private void done(String cmd, boolean show, String t, String g, Say where, boolean lost, Say bad) {
        language(Lang.inReport("\n" + t)); busy = false; sleep(true); StringBuilder all = new StringBuilder(), act = new StringBuilder(); String[] l = t.split("\n");
        boolean put = cmd.startsWith("install"), remove = cmd.equals("remove"), ok = bad == null && ended(t) && t.contains(END + "0"), other = false;
        for (int i = 0; i < l.length; i++) if (l[i].startsWith("= ")) {
            String s = l[i].substring(2); all.append(s).append('\n');
            boolean bytes = s.startsWith("DIFF") && s.contains("code intact"); other |= bytes;
            if (s.startsWith("FAIL")) act.append(Lang.line(s.substring(4).trim())).append('\n');
            else if (s.startsWith("Looks: UNEXPECTED") || (put || remove) && !bytes && (s.startsWith("Note:") || s.startsWith("A Recipe Lab") || s.startsWith("Toning: gone"))) act.append(Lang.line(s)).append('\n');
        }
        if (g.length() > 0) grain.read("\n" + g);
        Say why = bad != null ? bad : Grain.problem(g);
        if (cmd.equals("grain")) {
            v.news = why != null ? state() : Lang.t(grain.wanted ? "grain_on" : "grain_off");
            if (why != null) v.alert = Lang.t(grain.wanted ? "grain_not_on" : "grain_not_off", why) + "\n" + where; else if (lost) more("no_report");
            paint(); picture(); return;
        }
        String report = all + "\n" + Grain.lines(g) + "\n" + where; read(l);
        if (!put && !remove || !ok) why = null;
        grain.failed = put && why != null;
        if (why != null) act.append(Lang.t(remove ? "grain_stays" : grain.wanted ? "grain_failed" : "grain_not_out", why)).append('\n');
        if (other && act.length() == 0) act.append(Lang.t("other_version")).append('\n');
        if (bad != null) { v.alert = report = bad.toString(); }
        else if (act.length() > 0) v.alert = act.toString() + where;
        if (put && ok) remind = true; else if (remove && ok || lookOn) remind = false;
        v.news = put && ok ? Lang.t("done") : remove && ok ? Lang.t("removed") : state();
        if (lost && v.alert == null) more("no_report");
        if (show) { v.text = (Lang.on == Lang.EN ? "" : state() + "\n\n") + report; v.top = 0; }
        paint(); picture();
    }

    /** the menu's language, as the tool found it, is the app's from now on; it is kept for the next start */
    private void language(String m) {
        if (m == null || m.equals(menu)) return;
        menu = m; int was = Lang.on; Lang.on = Lang.menu(m);
        if (Lang.on != was && v.list != null && raw == null) v.list = Lang.looks();
        SharedPreferences.Editor p = getSharedPreferences("looks", MODE_PRIVATE).edit(); p.putString("language", android + "=" + m); p.commit();
    }

    /** what is in the camera, from the tool's report */
    private void read(String[] l) {
        int[] k = new int[BOXES]; boolean in = false, not = false; int seen = 0; repair = false; lookOn = true;
        for (int i = 0; i < l.length; i++) {
            String s = l[i];
            if (s.startsWith("= Looks: INSTALLED")) in = true;
            else if (s.startsWith("= Looks: not installed")) { not = true; lookOn = false; }
            else if (s.startsWith("= Look on now: none")) lookOn = false;
            else if (s.startsWith("= Toning: gone") || s.startsWith("= Note: box ") || s.startsWith("= Box ") && (s.contains("menu language changed") || s.contains("failed read") || s.contains("(name") || s.contains("(not on the rear dial)"))) repair = true;
            if (s.startsWith("= Box ") && s.length() > 9 && s.charAt(7) == ':') {
                int b = s.charAt(6) - '1', w = s.indexOf(" (", 9), f = s.indexOf("  ", 9); if (f >= 0 && (w < 0 || f < w)) w = f;      /* after the name: what is wrong with it, or a failed read */
                String name = w < 0 ? s.substring(9) : s.substring(9, w);
                for (int n = 0; b >= 0 && b < BOXES && n < Looks.NAMES.length; n++) if (Looks.NAMES[n].equals(name)) { k[b] = n; seen |= 1 << b; }
            }
        }
        inside = not && !in ? new int[BOXES] : in && seen == (1 << BOXES) - 1 ? k : null;
    }

    /** for the test of the new screen: its size, the keys that came, and how the live picture went */
    private void notes() {
        try {
            DisplayMetrics m = getResources().getDisplayMetrics(); StringBuilder s = new StringBuilder("== screen ").append(m.widthPixels).append(" x ").append(m.heightPixels).append(", density ").append(m.density)
                .append(", menus ").append(v.getWidth()).append(" x ").append(v.getHeight()).append("\n  language: Android ").append(android).append(", at first ").append(Lang.ANDROID[first]).append(", menu ").append(menu).append(", now ").append(Lang.ANDROID[Lang.on]).append("\n  live picture:").append(live.story()).append(tales).append("\n  left ").append((SystemClock.elapsedRealtime() - lastKey) / 1000).append(" s after the last key\n  keys, number and times:");
            for (Integer k : keys.keySet()) s.append(' ').append(k).append(':').append(keys.get(k));
            File d = new File(Environment.getExternalStorageDirectory(), "A7BOXES"); if (!d.isDirectory() && !d.mkdirs()) return;
            FileOutputStream o = new FileOutputStream(new File(d, "SCREEN.TXT"), true);
            try { o.write(s.append('\n').toString().getBytes("ISO-8859-1")); o.getFD().sync(); } finally { o.close(); }
        } catch (Throwable t) {}
    }

    File prepare() throws IOException { return prepare("a7boxes"); }

    /** a tool, ready to be run by the camera's shell; old result files go */
    File prepare(String tool) throws IOException {
        File dir = getFilesDir(), exe = new File(dir, tool);
        File[] old = dir.listFiles();
        for (int i = 0; old != null && i < old.length; i++) if (old[i].getName().startsWith("r")
            /* a "go" file must outlive a command that the shell runs late */
            && (!old[i].getName().contains("go") || Math.abs(System.currentTimeMillis() - old[i].lastModified()) > 600000)) old[i].delete();
        File tmp = new File(dir, tool + ".tmp");
        InputStream in = getAssets().open(tool);
        FileOutputStream o = new FileOutputStream(tmp);
        try { copy(in, o); } finally { o.close(); in.close(); }
        if (!tmp.setExecutable(true, false) || !tmp.setReadable(true, false) || !tmp.renameTo(exe)) throw new IOException("cannot prepare the tool");
        return exe;
    }

    /** Sends a command to the camera's shell; its report goes to a file. */
    static void send(File exe, String cmd, File result) throws IOException {
        new FileOutputStream(result).close();
        result.setWritable(true, false);
        String r = "'/android" + result.getAbsolutePath() + "'";
        nativeExec("'/android" + exe.getAbsolutePath() + "' " + cmd + " >" + r + " 2>&1; echo " + END + "$? >>" + r);
    }

    static boolean ended(String report) { int m = report.lastIndexOf(END); return m >= 0 && report.indexOf('\n', m) > 0; }

    static String exec(File dir, File exe, String cmd) throws Exception {
        /* The camera's shell drops commands while another app holds it, so ask again. Running one twice is harmless:
         * a second install or remove finds nothing to do. New file names each time keep an old result from being taken for this one. */
        String id = Long.toString(System.nanoTime(), 36);
        File[] res = new File[9];
        for (int i = 0; i < res.length; i++) {
            res[i] = new File(dir, "r" + id + i);
            send(exe, cmd, res[i]);
            long until = SystemClock.elapsedRealtime() + 20000;
            while (SystemClock.elapsedRealtime() < until) {
                for (int k = 0; k <= i; k++) {
                    String t = read(res[k]);
                    if (ended(t)) return t;
                }
                Thread.sleep(200);
            }
        }
        throw new IOException("the camera's shell did not answer");
    }

    private static void copy(InputStream in, java.io.OutputStream o) throws IOException {
        byte[] b = new byte[8192]; int n;
        while ((n = in.read(b)) > 0) o.write(b, 0, n);
    }

    static String read(File f) throws IOException {
        InputStream in = new FileInputStream(f);
        try { ByteArrayOutputStream o = new ByteArrayOutputStream(); copy(in, o); return o.toString("ISO-8859-1"); } finally { in.close(); }
    }

    private static String save(String text) throws IOException {
        File d = new File(Environment.getExternalStorageDirectory(), "A7BOXES");
        if (!d.isDirectory() && !d.mkdirs()) throw new IOException("cannot make the folder");
        for (int i = 1; i < 1000; i++) {
            File f = new File(d, "LOG" + (i < 10 ? "0" : "") + i + ".TXT");
            if (f.exists()) continue;
            FileOutputStream o = new FileOutputStream(f);
            try { o.write(text.getBytes("ISO-8859-1")); o.getFD().sync(); } finally { o.close(); }
            return "A7BOXES/" + f.getName();
        }
        throw new IOException("folder full");
    }
}
