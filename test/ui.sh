#!/bin/bash
# The start page and Choose looks (keys, what is drawn, saved choice, who holds the camera) and the settings of the boxes, on the PC, with stand-ins for Android
# and for the camera's tool. Run on Linux or in WSL. "bash test/ui.sh <folder>" also puts pictures of the pages there.
set -e
S=$(cd "$(dirname "$0")/.."; pwd); SHOTS=${1:+$(realpath "$1")}; D=$(mktemp -d); trap 'rm -rf "$D"' EXIT; cd "$D"
w(){ mkdir -p "$(dirname "$1")"; cat > "$1"; }
w android/os/Bundle.java <<<'package android.os; public class Bundle {}'
w android/os/Environment.java <<<'package android.os; public class Environment { public static java.io.File getExternalStorageDirectory(){ return new java.io.File("card"); } }'
w android/os/SystemClock.java <<<'package android.os; public class SystemClock { public static long elapsedRealtime(){ return System.currentTimeMillis(); } }'
w android/content/SharedPreferences.java <<<'package android.content; public class SharedPreferences { static final java.util.HashMap<String,String> M=new java.util.HashMap<String,String>(); public static class Editor { public Editor putString(String a,String b){ M.put(a,b); return this; } public boolean commit(){ return true; } } public Editor edit(){ return new Editor(); } public String getString(String a,String d){ return M.containsKey(a)?M.get(a):d; } public static void put(String a,String b){ M.put(a,b); } }'
w android/view/KeyEvent.java <<<'package android.view; public class KeyEvent { public static final int ACTION_DOWN=0, ACTION_UP=1; int a,s,r; public KeyEvent(int a,int s,int r){ this.a=a; this.s=s; this.r=r; } public int getAction(){ return a; } public int getScanCode(){ return s; } public int getRepeatCount(){ return r; } }'
w android/app/Activity.java <<<'package android.app; public class Activity extends android.content.Context { protected void onResume(){} protected void onPause(){} public android.content.res.Resources getResources(){ return new android.content.res.Resources(); } public static final int MODE_PRIVATE=0; public boolean done; protected void onCreate(android.os.Bundle b){} public void setContentView(android.view.View v){} public boolean dispatchKeyEvent(android.view.KeyEvent e){ return false; } protected void onDestroy(){} public android.content.ContentResolver getContentResolver(){ return new android.content.ContentResolver(); } public void finish(){ done=true; } public static volatile int late; public void runOnUiThread(Runnable r){ late++; try { r.run(); } finally { late--; } } public android.content.SharedPreferences getSharedPreferences(String n,int m){ return new android.content.SharedPreferences(); } public java.io.File getFilesDir(){ return new java.io.File("files").getAbsoluteFile(); } public String getPackageCodePath(){ return "/data/app/com.a7boxes-1.apk"; } public android.content.AssetManager getAssets(){ return new android.content.AssetManager(); } }'
w android/content/AssetManager.java <<<'package android.content; public class AssetManager { public java.io.InputStream open(String s){ return new java.io.ByteArrayInputStream(new byte[9]); } public static boolean gone; public android.content.res.AssetFileDescriptor openFd(String s) throws java.io.IOException { if(gone||!s.equals("grain.bin")) throw new java.io.FileNotFoundException(s); return new android.content.res.AssetFileDescriptor(); } }'
. "$S/test/stubs.sh"
w com/a7boxes/Ui.java <<'E'
package com.a7boxes;
import android.view.KeyEvent;
import java.lang.reflect.Field;
public class Ui {
    static BoxesActivity a;
    static Object f(String n) throws Exception { Field x = BoxesActivity.class.getDeclaredField(n); x.setAccessible(true); return x.get(a); }
    static MenuView v() throws Exception { return (MenuView) f("v"); }
    static String news() throws Exception { return String.valueOf(v().news); }
    static int shot; static String dir = "";
    /** everything on the screen; fails if anything is drawn past its edge */
    static String screen(String name) throws Exception {
        java.awt.image.BufferedImage m = new java.awt.image.BufferedImage(640, 480, 1); java.awt.Graphics2D g = m.createGraphics();
        g.setPaint(new java.awt.GradientPaint(0, 0, new java.awt.Color(0xbfdcee), 0, 480, new java.awt.Color(0x6f9a52))); g.fillRect(0, 0, 640, 480); g.setColor(new java.awt.Color(0xf4f4f4)); g.fillRect(0, 300, 640, 60);
        android.graphics.Canvas c = new android.graphics.Canvas(g); v().onDraw(c);
        if (name != null && dir.length() > 0) javax.imageio.ImageIO.write(m, "png", new java.io.File(dir, ++shot + "-" + name + ".png"));
        if (c.off.length() > 0) { System.out.println("FAIL drawn past the edge: " + c.off); System.exit(1); }
        String s = ""; for (String x : c.said) s += x + "\n"; return s;
    }
    static String screen() throws Exception { return screen(null); }
    /* the camera's shell and the tool: what is installed, and a report as a7boxes writes it */
    static volatile int moved = -1;  /* the menu language was changed: the box whose name the tool cannot read first, or -1 */
    static volatile String menu;      /* the menu's language as the tool finds it, or null: not said */
    static String[] in; static volatile String lookOn = "none"; static volatile String last = "", extra = ""; static volatile int code, hold; static volatile boolean twice, drop;
    /* the tool's preview: puts on what stands in the file until that says 99. pics: what was on the picture; mute: commands the shell drops */
    static volatile int alive, mute, sent; static volatile boolean both, quit1; static volatile String pics = "", refuse, plain = "";
    static void preview(final String go, final String res) {
        sent++; if (mute > 0) { mute--; return; } if (com.sony.scalar.hardware.CameraEx.held != 1) both = true;
        new Thread() { public void run() { try {
            java.io.FileOutputStream o = new java.io.FileOutputStream(res, true); if (!new java.io.File(go + "l").createNewFile()) { o.write("= FAIL  already started, or no room; nothing changed\nA7EXIT=1\n".getBytes()); return; }
            if (refuse != null) { o.write(("= FAIL  " + refuse + "\nA7EXIT=1\n").getBytes()); return; }
            alive++; o.write("= PREVIEW READY\n".getBytes()); String on = "98"; int beats = 0; String was = "";
            while (!quit1) {
                String t = new String(java.nio.file.Files.readAllBytes(java.nio.file.Paths.get(go))); if (!t.matches("(\\d\\d) \\d{4} \\1\n")) throw new Error("line: " + t); String n = t.substring(0, 2); if (!t.equals(was)) { was = t; beats++; }
                if (n.equals("99")) break; if (!n.equals(on)) { on = n; Thread.sleep(30); pics += Integer.parseInt(n) + " "; o.write(("= SHOWS " + Integer.parseInt(n) + plain + "\n").getBytes()); } Thread.sleep(5);
            }
            Thread.sleep(40); android.hardware.Camera.log += "end "; alive--; o.write("= OK    the camera is as before\nA7EXIT=0\n".getBytes()); o.close();
        } catch (Exception e) { e.printStackTrace(); } } }.start();
    }
    /* the grain tool: what is in the camera (null: nothing), a failure to give, and every command of both tools in order */
    static volatile String gr, gfail, gnote = "", order = "";
    static void grain(String c) {
        final String[] q = c.split("'"); final String cmd = q[2].trim().split(" ")[0]; if (!q[2].equals(" " + cmd + " /proc ") || !q[3].equals("/android/data/app/com.a7boxes-1.apk") || !q[4].equals(" 1234 >")) throw new Error(c);
        order += "g:" + cmd + " "; if (com.sony.scalar.hardware.CameraEx.held != 0) twice = true; if (alive > 0) both = true;
        new Thread() { public void run() { try {
            Thread.sleep(hold / 3); boolean bad = gfail != null && !cmd.equals("status"); if (!bad) { if (cmd.equals("looks")) { gr = "on"; gnote = ""; } if (cmd.equals("plain") && gr != null) gr = "off"; if (cmd.equals("remove")) gr = null; }
            java.io.FileOutputStream o = new java.io.FileOutputStream(q[5].substring(8), true); o.write(("a7grain 1 " + cmd + "\n" + (bad ? "= FAIL  " + gfail + "\n" : "") + (gr == null ? "= Hook: not installed\n" : "= Hook: INSTALLED\n= Photos seen: 2\n= Grain: " + (gr.equals("on") ? "WITH THE LOOKS" : "off") + "\n" + gnote) + "A7EXIT=" + (bad ? 1 : 0) + "\n").getBytes()); o.close();
        } catch (Exception e) { e.printStackTrace(); } } }.start();
    }
    static void shell(final String c) {
        if (c.contains("/a7grain'")) { grain(c); return; }
        if (c.contains("' preview '")) { String[] q = c.split("'"); preview(q[3].substring(8), q[5].substring(8)); return; } if (alive > 0) both = true;
        if (com.sony.scalar.hardware.CameraEx.held != 0) twice = true;
        final String[] q = c.split("'"); final String cmd = q[2].trim().replaceAll(" >$", ""); last = cmd; order += "l:" + cmd.split(" ")[0] + " ";
        new Thread() { public void run() { try {
            Thread.sleep(hold);
            if (cmd.startsWith("install") && code == 0) { moved = -1; in = cmd.substring(8).split(","); for (int i = 0; i < 6; i++) in[i] = Looks.NAMES[Integer.parseInt(in[i])]; }
            if (cmd.equals("remove") && code == 0) in = null;
            if (cmd.startsWith("install") || in == null) lookOn = "none"; String r = "a7boxes 7 " + cmd + "\n" + (menu == null ? "" : "  menu language " + menu + "\n") + (code != 0 ? "= FAIL  checks did not pass; nothing written\n" : "") + (in == null ? "= Looks: not installed\n" : "= Looks: INSTALLED\n= Look on now: " + lookOn + "\n");
            for (int i = 0; in != null && i < 6; i++) r += "= Box " + (i + 1) + ": " + in[i] + (moved < 0 || in[i].startsWith("Sony") ? "" : (i == moved ? "  first failed read at 0x0ed57540, error 5\n" : "") + " (the menu language changed: choose Install looks again for the name)") + "\n";
            java.io.FileOutputStream o = new java.io.FileOutputStream(q[3].substring(8), true); o.write((r + extra + "A7EXIT=" + code + "\n").getBytes()); o.close();
        } catch (Exception e) { e.printStackTrace(); } } }.start();
    }
    static void idle() throws Exception { long e = System.currentTimeMillis() + 8000; while ((Boolean) f("busy") || android.app.Activity.late > 0 || f("pre") != null && ((Preview) f("pre")).waiting()) { if (System.currentTimeMillis() > e) throw new Error("stuck: " + screen()); Thread.sleep(5); } }
    static void raw(int... k) throws Exception { for (int s : k) { a.dispatchKeyEvent(new KeyEvent(0, s, 0)); a.dispatchKeyEvent(new KeyEvent(1, s, 0)); } }
    static void key(int... k) throws Exception { for (int s : k) { idle(); raw(s); } idle(); screen(); }
    static void ok(String n, boolean c) throws Exception { System.out.println((c ? "PASS " : "FAIL ") + n); if (!c) { System.out.println(screen() + "\nlast " + last); System.exit(1); } }
    /** the camera's settings, like the real ones: a byte per number */
    static class Fake extends BoxSettings.Store {
        java.util.TreeMap<Integer, Integer> m = new java.util.TreeMap<Integer, Integer>(); int writes, syncs, locked, failAt = -1;
        Fake() { int[] st = { 4, 2, 3, 1, 14, 6 }; for (int i = 0; i < 6; i++) { m.put(0x107075c + i, st[i]); m.put(0x1070a0f + i, i % 3); m.put(0x1070a15 + i, 255); m.put(0x1070a1b + i, 253); } m.put(0x1070762, 255); use(255, 2, 255, 1, 254); }
        void use(int b, int st, int c, int sa, int sh) { m.put(0x1070762, b); m.put(0x1070175, st); m.put(0x1070178, c); m.put(0x1070187, sa); m.put(0x107018a, sh); }
        String inUse() { return m.get(0x1070762) + " " + m.get(0x1070175) + " " + m.get(0x1070178) + " " + m.get(0x1070187) + " " + (byte) (int) m.get(0x107018a); }
        int attr(int id) { return !m.containsKey(id) ? -5 : id == locked ? 1 : 0; }
        int read(int id) { return m.containsKey(id) ? m.get(id) : -5; }
        int write(int id, int v) { if (++writes == failAt) return -7; if (!m.containsKey(id) || v < 0 || v > 255) throw new RuntimeException("write to " + id); m.put(id, v); return 0; }
        void sync() { syncs++; }
        String box(int b) { return m.get(0x107075b + b) + " " + (byte) (int) m.get(0x1070a0e + b) + " " + (byte) (int) m.get(0x1070a14 + b) + " " + (byte) (int) m.get(0x1070a1a + b); }
    }
    static void boxes() throws Exception {
        int[] look = { 1, 2, 5, 17, 0, 10 };
        Fake f = new Fake(); BoxSettings.store = f; String r = BoxSettings.set(look); System.out.println(r);
        ok("boxes set to Standard, 0, 0 and the look's sharpness", f.box(1).equals("1 0 0 -1") && f.box(2).equals("1 0 0 -2") && f.box(3).equals("1 0 0 0") && f.box(4).equals("1 0 0 0") && f.box(6).equals("1 0 0 -2") && f.syncs == 1);
        ok("  a box without a look is left alone", f.box(5).equals("14 1 -1 -3")); ok("  what stood there is in the report", r.contains("= Box 1 set to Standard 0/0/-1 (was Portrait 0/-1/-3)"));
        int w = f.writes; BoxSettings.set(look); ok("  again: nothing to write", f.writes == w && f.syncs == 1);
        f.m.put(0x1070a1b, 2); f.m.put(0x1070a10, 3); f.m.put(0x107075e, 2); BoxSettings.set(look); ok("installing again resets own changes", f.box(1).equals("1 0 0 -1") && f.box(2).equals("1 0 0 -2") && f.box(3).equals("1 0 0 0") && f.writes == w + 3);
        ok("  report shows them", BoxSettings.show(look).contains("box 1 is set to Standard 0/0/-1") && !BoxSettings.show(look).contains("Note"));
        f = new Fake(); BoxSettings.store = f; f.locked = 0x1070a20; r = BoxSettings.set(look); ok("protected: nothing written, and said", f.writes == 0 && r.contains("protects"));
        f = new Fake(); BoxSettings.store = f; f.m.put(0x1070a18, 77); r = BoxSettings.set(look); ok("strange value: nothing written, and said", f.writes == 0 && r.contains("not as expected"));
        f = new Fake(); BoxSettings.store = f; f.m.remove(0x1070761); r = BoxSettings.set(look); ok("setting not there: nothing written", f.writes == 0 && r.contains("not as expected"));
        f = new Fake(); BoxSettings.store = f; f.failAt = 2; r = BoxSettings.set(look); ok("one write fails: that box is named, the others are set", r.contains("box 1 could not be set") && f.box(2).equals("1 0 0 -2") && f.syncs == 1);
        ok("  and Check notes a box not on Standard", new Object() { boolean x() { ((Fake) BoxSettings.store).m.put(0x107075c, 4); return BoxSettings.show(new int[] { 1, 0, 0, 0, 0, 0 }).contains("= Note: box 1 is not set to Standard"); } }.x());
    }
    static String cam() { java.util.TreeMap<String, String> m = android.hardware.Camera.on.m; return m.get("color-mode") + " " + m.get("contrast") + " " + m.get("saturation") + " " + m.get("sharpness") + " " + m.get("other"); }
    static void cam(String mode) { android.hardware.Camera.Parameters p = new android.hardware.Camera.Parameters(); p.set("color-mode", mode); p.set("contrast", "-1"); p.set("saturation", "1"); p.set("sharpness", "-2"); p.set("other", "x"); android.hardware.Camera.on = p; }
    static void live() throws Exception {
        int[] look = { 1, 2, 3, 17, 0, 10 }; String todo = "Pick another box, then box 6 again";
        Fake f = new Fake(); BoxSettings.store = f; cam("vivid"); BoxSettings.set(look); ok("no box in use: the running style is left alone", f.inUse().equals("255 2 255 1 -2") && cam().equals("vivid -1 1 -2 x"));
        f.use(5, 2, 255, 1, 254); String r = BoxSettings.set(look); System.out.println(r); ok("box 6 in use on Vivid: camera now runs Standard with the look's sharpness", f.inUse().equals("5 1 0 0 -2") && cam().equals("standard 0 0 -2 x") && !r.contains("Note"));
        f.use(5, 1, 0, 0, 254); cam("vivid"); r = BoxSettings.set(look); ok("  settings right but camera still on Vivid: left alone, and said", r.contains(todo) && cam().startsWith("vivid"));
        f.use(5, 2, 0, 0, 0); cam("sepia"); r = BoxSettings.set(look); ok("camera runs something else: left alone, and said", cam().startsWith("sepia") && r.contains(todo));
        f.use(4, 2, 0, 0, 0); cam("vivid"); int w = f.writes; BoxSettings.set(look); ok("box in use has no look: nothing changed", f.writes == w && cam().startsWith("vivid"));
        f.use(5, 2, 0, 0, 0); f.locked = 0x1070187; w = f.writes; r = BoxSettings.set(look); ok("protected: nothing changed, and said", f.writes == w && cam().startsWith("vivid") && r.contains(todo)); f.locked = 0;
        f.use(5, 77, 0, 0, 0); r = BoxSettings.set(look); ok("strange value: nothing changed, and said", f.writes == w && r.contains(todo));
        f.use(5, 2, 0, 0, 0); android.hardware.Camera.deaf = true; r = BoxSettings.set(look); ok("camera does not take it: said", r.contains(todo)); android.hardware.Camera.deaf = false;
        ok("the camera is always let go", com.sony.scalar.hardware.CameraEx.held == 0);
    }
    static void open() throws Exception { a = new BoxesActivity(); a.onCreate(null); a.onResume(); android.view.SurfaceView.last.come(); idle(); }
    static void quit() { a.onPause(); a.onDestroy(); }
    static int look5() throws Exception { return ((int[]) f("look"))[4]; }
    static int held() { return com.sony.scalar.hardware.CameraEx.held; }
    static final int U = 103, D = 108, L = 105, R = 106, OK = 232, SH = 518, S1 = 516, M = 514;
    static String log() { return android.hardware.Camera.log; }
    /** the looks on the live picture */
    static void looks() throws Exception {
        Fake f = new Fake(); BoxSettings.store = f; f.use(255, 1, 0, 0, 1); in = null; code = 0; android.content.SharedPreferences.put("box2", "velvia"); open(); int n1 = box(0);
        pics = ""; android.hardware.Camera.log = ""; key(OK); ok("page opened: no look on the picture yet", pics.equals("") && f("pre") != null); key(D, D, U); ok("  nor by moving through the boxes", pics.equals(""));
        plain = " without toning"; key(OK); ok("list opened: that box's look is on the picture", pics.equals("8 ")); ok("  toning not possible yet: no word about it", !screen("preview-toning").contains("oning")); plain = "";
        key(D, D, D); ok("  scrolling changes nothing", pics.equals("8 ")); key(OK); ok("  centre: the chosen look", pics.equals("8 11 ") && !said("preview", "Putting") && news().startsWith("Box 2: ")); key(OK); ok("  the same again: nothing new", pics.equals("8 11 "));
        for (int i = 0; i < 11; i++) key(U); key(OK); ok("  Sony's own", pics.equals("8 11 0 ") && said(null, "Sony's Standard")); raw(D, OK, D, OK, D, OK); idle(); ok("  three quickly: the last one is on", pics.endsWith(" 3 ") && box(1) == 3);
        key(L); ok("  back to the boxes: it stays on", alive == 1); int s0 = sent; key(M); ok("page closed: the preview has ended, the live picture stays", alive == 0 && held() == 1 && f("pre") == null && sent == s0); ok("  on Standard the style was never touched", !log().contains("set "));
        cam("vivid"); quit(); f.use(255, 2, 255, 1, 254); open(); android.hardware.Camera.log = ""; key(OK, R); ok("another style in use: Standard for the preview", cam().equals("standard 0 0 0 x")); key(OK, M, M); ok("  put back at the end, after the tool has let go", cam().equals("vivid -1 1 -2 x") && log().equals("set end set "));
        key(OK, OK, OK); a.onPause(); ok("camera switched off, or the app left: all put back at once", alive == 0 && held() == 0 && log().endsWith("set end set off ") && cam().startsWith("vivid")); pics = ""; a.onResume(); idle(); Thread.sleep(150); idle(); ok("  back again: the box's look is on again", held() == 1 && pics.equals(box(0) + " ") && v().list != null); key(M);
        last = ""; key(U, OK); ok("Install: the preview ends first, then the start page", last.startsWith("install") && held() == 1 && home() && !both); key(OK, OK); ok("  Choose looks starts it anew", pics.endsWith(box(0) + " ")); key(M, M);
        lookOn = "Gold 200"; quit(); open(); android.hardware.Camera.log = ""; key(OK, OK, M, M); ok("a box's look is on: the style is not touched", !log().contains("set ")); lookOn = "none";
        refuse = "the camera's colours are not settled; nothing changed."; key(OK, OK); until(); ok("refused: said, once", v().alert != null && said("preview-refused", "not settled")); int s1 = sent; key(OK, D, OK); ok("  choosing works all the same", v().alert == null && sent == s1 && said(null, "Not shown in the picture") && box(0) != n1); refuse = null; key(M, M, OK, OK); ok("  page opened again: tried again", pics.endsWith(box(0) + " ")); key(M);
        quit1 = true; until(); ok("the preview ends by itself: said", f("pre") == null && said(null, "has ended")); quit1 = false; key(OK); ok("  the list starts it again", alive == 1 && pics.endsWith(box(0) + " ")); key(M, M);
        Preview.tryMs = 300; mute = 1; key(OK, OK); ok("the shell drops the command: sent again", alive == 1); key(M, M); mute = 9; key(OK); raw(OK); until(); ok("  drops all: said", v().alert != null && said(null, "did not answer")); key(OK, M, M); mute = 0; Preview.tryMs = 5000;
        hold = 0; key(OK, OK); quit(); ok("quitting with the preview on: all put back", alive == 0 && held() == 0 && cam().startsWith("vivid")); BoxSettings.store = new Fake(); in = null; open();
    }
    static int box(int i) throws Exception { return ((int[]) f("look"))[i]; }
    /** the start page as it is after installing, with nothing in the way */
    static boolean home() throws Exception { return !(Boolean) f("choosing") && v().row == 0 && v().alert == null && !a.done && f("pre") == null; }
    /** on the screen, wherever its lines are broken */
    static boolean said(String name, String t) throws Exception { return screen(name).replace('\n', ' ').contains(t); }
    /** the row Grain, and the two tools one after the other */
    static void grains() throws Exception {
        in = null; gr = null; lookOn = "none"; BoxSettings.store = new Fake(); android.content.SharedPreferences.put("box1", "trix"); android.content.SharedPreferences.put("box2", "velvia"); open(); order = "";
        key(D, D); ok("Grain: with the looks from the start", v().row == 2 && screen("grain").contains("Grain\nWith the looks\n")); key(R); ok("  right does nothing", order.equals("") && screen().contains("With the looks"));
        key(OK); ok("  centre, no looks in: Off, and the tool is not run", order.equals("") && screen().contains("Grain\nOff\n") && news().equals("Grain is off.")); quit(); open(); ok("  kept", screen().contains("Grain\nOff\n")); key(D, D, OK); ok("  and on again: comes with Install", screen().contains("With the looks") && news().contains("when you install them"));
        key(U, U, OK, OK); ok("a look's grain is named", news().startsWith("Box 1: Tri-X 400, sharpness 0, strong grain")); key(L, D, OK); ok("  none for Velvia", news().startsWith("Box 2: Velvia 50, sharpness 0, no grain")); key(L); order = ""; key(U, U, OK); ok("Install: looks first, then grain", order.equals("l:install g:looks ") && gr.equals("on") && news().startsWith("Installed. Now pick") && home());
        String log = ""; for (java.io.File x : new java.io.File("card/A7BOXES").listFiles()) { String s = new String(java.nio.file.Files.readAllBytes(x.toPath())); if (s.contains("a7boxes 7 install") && s.contains("\n== grain\na7grain 1 looks\n")) log = s; } ok("  both reports on the card", log.length() > 0);
        key(OK, U); ok("  the row says so", screen().contains("Install\nInstalled\n")); order = ""; key(OK); ok("  again: nothing to do", order.equals("") && (Boolean) f("choosing")); key(M); ok("  start page", !(Boolean) f("choosing"));
        order = ""; key(D, D, OK); ok("switched off: at once, looks stay", order.equals("g:plain ") && gr.equals("off") && in != null && news().equals("Grain is off.") && held() == 1 && v().alert == null); order = ""; key(OK); ok("  and on", order.equals("g:looks ") && gr.equals("on") && news().contains("when a photo is saved")); ok("  the reminder to pick a box is still there", (Boolean) f("remind")); screen("grain-on");
        gnote = "= Note: the grain file has moved, install again\n"; quit(); open(); ok("app updated: Install is needed again", screen("grain-moved").contains("but Install is needed")); key(OK, U); ok("  offered", screen().contains("Needed again")); order = ""; key(OK); ok("  works", order.equals("l:install g:looks ") && home());
        gfail = "checks did not pass; nothing written"; gr = null; key(OK, U, U, OK, D, OK, L, D, OK); ok("only the grain fails: the looks are in, and the reason is said", v().alert != null && said("grain-failed", "Looks installed, without grain: checks did not pass") && in != null && news().startsWith("Installed.")); key(OK); ok("  Install stays open", (Boolean) f("choosing") && screen().contains("Needed again")); key(M); quit(); open(); ok("  said on the next start", screen().contains("without grain")); gr = "on"; key(D, D, OK); ok("switching fails: said", said("grain-switch-failed", "Grain could not be switched off: checks did not pass")); key(OK); ok("  and what is in the camera now", said(null, "still with grain")); gfail = null; key(OK); ok("  the row still works", gr.equals("on") && screen().contains("With the looks"));
        gr = null; quit(); open(); android.content.AssetManager.gone = true; key(OK, U, OK); ok("no grain file in the app: said, looks in", said(null, "Looks installed, without grain") && in != null); key(OK); android.content.AssetManager.gone = false; key(OK); ok("  then it works", gr.equals("on") && home());
        code = 1; key(OK, OK, D, OK, L, U, U); while (v().row != 6) key(D); order = ""; key(OK); ok("looks refused: grain not touched", order.equals("l:install g:status ") && v().alert != null); key(OK, M); code = 0; if (v().alert != null) key(OK);
        gfail = "not fully removed: pull the battery"; key(D, D, D, D); order = ""; key(OK); ok("Remove: grain first, then the looks; grain fails: said", order.equals("g:remove l:remove ") && in == null && said("grain-stays", "Looks removed, but the grain is still in the camera: not fully removed")); key(OK); gfail = null; order = ""; key(OK); ok("  again", order.equals("g:remove l:remove ") && gr == null && news().equals("Looks removed.") && v().alert == null);
        android.content.SharedPreferences.put("grain", "off"); quit(); open(); order = ""; key(OK, U, OK); ok("Install with grain off", order.equals("l:install g:plain ") && gr == null && home()); key(OK); in = null; key(M); android.content.SharedPreferences.put("grain", "on"); quit(); open();
    }
    /** coming back to the app, and quitting after Install */
    static void back() throws Exception {
        Fake f = new Fake(); BoxSettings.store = f; f.use(255, 1, 0, 0, 0); in = null; open(); key(OK, U, OK); ok("installed: the line says what to do", news().contains("Now pick your box once")); lookOn = "Nineties"; a.onPause(); a.onResume(); idle(); ok("back in the app: the camera is looked at again", last.equals("recheck") && held() == 1 && !(Boolean) f("remind"));
        android.hardware.Camera.log = ""; key(OK, OK); ok("  a box's look is on: style not touched", !log().contains("set ")); a.onPause(); lookOn = "none"; f.use(255, 2, 0, 1, 0); cam("vivid"); a.onResume(); idle(); Thread.sleep(150); idle(); ok("a style picked while the app was left open: Standard for the preview", cam().startsWith("standard 0 0 0") && v().list != null && pics.endsWith(box(0) + " ")); key(M, M); ok("  and back", cam().startsWith("vivid"));
        key(OK, D, OK); a.dispatchKeyEvent(new KeyEvent(0, 516, 0)); ok("Choose looks, half-press held: only the picture, and it focuses", screen("bare").equals("") && android.hardware.Camera.log.endsWith("af ")); a.dispatchKeyEvent(new KeyEvent(0, 516, 1)); a.dispatchKeyEvent(new KeyEvent(1, 516, 0)); ok("  let go: the list is back where it was", v().list != null && screen().contains("Portra 400") && android.hardware.Camera.log.endsWith("af af- ")); a.dispatchKeyEvent(new KeyEvent(0, 516, 0)); a.onPause(); ok("  left while held: the menus come back", !v().bare); a.onResume(); key(M, M);
        a.dispatchKeyEvent(new KeyEvent(0, 516, 0)); ok("  on the start page too", !(Boolean) f("choosing") && screen().equals("")); a.dispatchKeyEvent(new KeyEvent(1, 516, 0));
        ok("  and they come back", screen().contains("Choose looks")); key(OK); ok("Choose looks: only what is in the camera, no hint", news().equals("Looks: installed")); key(M); ok("  the same on the start page", news().equals("Looks: installed"));
        key(M); ok("nothing installed since: MENU quits at once", a.done); quit();
        open(); key(OK, OK, D, OK, L); hold = 300; pics = ""; key(U); raw(OK); boolean one = false, awake = false; while ((Boolean) f("busy") || android.app.Activity.late > 0) { awake |= android.content.Context.apo.endsWith("NO "); one |= news().contains("Installing 1 change. Do not switch off"); } hold = 0; idle(); ok("Install says how far it is", one && news().startsWith("Installed.")); ok("  and goes back to the start page, with the live picture", home() && held() == 1);
        ok("power save: held off while installing, allowed again after it", awake && android.content.Context.apo.endsWith("NORMAL ")); android.content.Context.apo = ""; a.onPause(); ok("  allowed when the app is left", android.content.Context.apo.endsWith("NORMAL ") && !android.content.Context.apo.contains("NO ")); a.onResume(); ok("  and on coming back", android.content.Context.apo.contains("NORMAL ")); idle(); key(OK); ok("  also with the preview on", f("pre") != null && android.content.Context.apo.endsWith("NORMAL "));
        key(M); ok("Choose looks opened and left after Install: still says to pick the box", !(Boolean) f("choosing") && news().equals("Installed. Now pick your box once in Creative Style.")); key(U, D);
        key(M); ok("  MENU there quits at once", a.done && v().alert == null); quit();
        open(); key(OK, OK, D, OK, L, U, OK); ok("Install, then MENU once: the app closes", home()); key(M); ok("  nothing is asked", a.done && v().alert == null); quit();
        open(); key(OK, OK, D, OK, L, U, OK, D, D, D, D, D, OK); ok("  the same with Quit", a.done && v().alert == null); quit(); in = null; BoxSettings.store = new Fake(); open();
    }
    /** starts the app: what the camera tells its apps, what the menu is in, and what was kept. Gives the language before the tool has answered */
    static int start(String tells, String m, String kept) throws Exception {
        String[] w = tells == null ? null : tells.split("_", 2); android.content.res.Configuration.tells = w == null ? null : new java.util.Locale(w[0], w[1]); menu = m; if (kept != null) android.content.SharedPreferences.put("language", kept);
        a = new BoxesActivity(); hold = 100; a.onCreate(null); int first = Lang.on; hold = 0; a.onResume(); android.view.SurfaceView.last.come(); idle(); return first;
    }
    static String log(boolean newest) throws Exception { int n = 1; while (new java.io.File("card/A7BOXES/LOG" + (n < 9 ? "0" : "") + (n + 1) + ".TXT").exists()) n++; return new String(java.nio.file.Files.readAllBytes(java.nio.file.Paths.get("card/A7BOXES/LOG" + (n < 10 ? "0" : "") + n + ".TXT")), "UTF-8"); }
    static String all(java.util.List<String> l) { StringBuilder s = new StringBuilder(); for (String x : l) s.append(x); return s.toString().replace(" ", ""); }
    /** the app follows the menu's language */
    static void lang() throws Exception {
        final String JA = "ルックを選ぶ\nRAWを現像\n粒状感\nルックに連動\n状態を確認\nルックを外す\n終了\n", VI = "Chọn màu phim\nXử lý RAW\nHạt phim\nTheo màu phim\nKiểm tra\nGỡ màu phim\nThoát\n", EN = "Choose looks\nDevelop a RAW\nGrain\nWith the looks\nCheck\nRemove looks\nQuit\n"; in = null; lookOn = "none"; BoxSettings.store = new Fake();
        ok("the camera tells its apps Japanese: so from the start", start("ja_JP", null, "") == Lang.JA && screen("ja-start").startsWith(JA)); quit(); ok("  Vietnamese", start("vi_VN", "vietnamese", "") == Lang.VI && screen("vi-start").startsWith(VI)); quit();
        ok("it tells English whatever the menu says: English, then the tool's answer", start("en_US", "japanese", "") == Lang.EN && screen().startsWith(JA)); quit(); ok("  the next time at once", start("en_US", "japanese", null) == Lang.JA && screen().startsWith(JA)); quit();
        ok("  menu changed: the old one, then the new one", start("en_US", "vietnamese", null) == Lang.JA && screen().startsWith(VI)); quit(); ok("  back to English", start("en_US", "english", null) == Lang.VI && screen().startsWith(EN)); quit();
        ok("it tells the new language: what was kept does not count", start("vi_VN", "vietnamese", "ja_JP=japanese") == Lang.VI && screen().startsWith(VI)); quit(); ok("the two differ: the menu's wins", start("ja_JP", "vietnamese", "") == Lang.JA && screen().startsWith(VI)); quit();
        ok("a language without a table: English", start("de_DE", "german", "") == Lang.EN && screen().startsWith(EN)); quit(); ok("  also after Japanese", start("en_US", "german", "en_US=japanese") == Lang.JA && screen().startsWith(EN)); quit(); ok("nothing known: English", start(null, "?", "") == Lang.EN && screen().startsWith(EN)); quit();
        ok("it tells an empty language: English, then the tool's answer", start("_", "japanese", "") == Lang.EN && screen().startsWith(JA)); quit(); ok("  the next time at once", start("_", "japanese", null) == Lang.JA); quit(); ok("  a language without a country, or nonsense: no harm", start("vi_", null, "") == Lang.VI && start("mdpi_", null, "") == Lang.EN); quit();
        start("en_US", "english", ""); key(D, D, D, OK); String en = v().text, enlog = log(true).replaceAll("menu language \\w+", ""); quit();
        for (int l = 1; l < 3; l++) {
            String[][] t = l == 1 ? TextJa.T : TextVi.T; String n = Lang.ANDROID[l]; start("en_US", Lang.MENU[l], "");
            key(D, D, D, OK); ok(n + ": Check says it in the language, then the report as it was", v().text.startsWith(Lang.t("not_installed") + "\n\nLooks: not installed\n") && v().text.substring(v().text.indexOf("\n\n") + 2).replaceAll("\n[^\n]*$", "").equals(en.replaceAll("\n[^\n]*$", "")) && v().text.contains(Lang.t("report_at", "A7BOXES/LOG"))); screen(n + "-check"); ok("  the one on the card is the same in every language", log(true).replaceAll("menu language \\w+", "").equals(enlog) && !enlog.contains("?")); key(M);
            String bad = "", tall = ""; for (int i = 0; i < t.length; i++) for (int k = 0; k < 2; k++) {
                String s = Lang.t(t[i][0], 6, "Kodachrome 64", "100-00006"); if (k == 0) v().news = s; else { v().news = null; v().alert = s; }
                java.awt.image.BufferedImage m = new java.awt.image.BufferedImage(640, 480, 1); android.graphics.Canvas c = new android.graphics.Canvas(m.createGraphics()); v().onDraw(c); java.util.List<String> said = c.said.subList(7, c.said.size()); if (k == 1) said = said.subList(0, said.size() - 1);
                if (c.off.length() > 0 || !all(said).equals(s.replace(" ", "").replace("\n", ""))) bad += t[i][0] + " " + c.off + said + "; "; tall += c.tall; for (String x : said) if ("。、」！？）ーっゃゅょッャュョ.".indexOf((x + " ").charAt(0)) >= 0) bad += "line starts with " + x + "; "; v().alert = null;
            }
            ok(n + ": every text fits, whole, with letters the camera has", bad.length() == 0 || say(bad)); ok("  no letter higher than its line", tall.length() == 0 || say(tall)); String rows = ""; java.util.List<String> drawn = java.util.Arrays.asList(screen().split("\n")); for (int i = 0; i < 6; i++) if (!drawn.contains(v().rows[i])) rows += v().rows[i] + " "; ok("  no row is cut short", rows.length() == 0 || say(rows));
            v().news = Lang.t("not_installed"); screen(n + "-long");
            /* beside an open list there is room for few letters: the longest the two pages can say there */
            String box = Lang.t("about_grain", 6, "Reggie Superia", -2, Lang.t("medium_grain")) + "\n", dev = "Kodachrome 64\n" + Lang.t("how_save") + "\n"; String[] far = { Lang.t("preview_ended"), box + Lang.t("not_shown"), box + Lang.t("putting"), Lang.t("about_own", 6, Lang.look(0)) + "\n" + Lang.t("as_standard"), Lang.t("preview_ending"), Lang.t("not_kept"), Lang.t("centre_develops"), Lang.t("developing", "Kodachrome 64"), Lang.t("saved_already"), Lang.t("not_developed"),
                dev + Lang.t("no_raw_report", Lang.line("folder full")), dev + Lang.t("no_raw_report", "/sdcard/A7BOXES/RAW.TXT (Read-only file system)") };
            v().list = Lang.looks(); v().at = 5; bad = ""; for (int i = 0; i < far.length; i++) { v().news = far[i]; java.awt.image.BufferedImage m = new java.awt.image.BufferedImage(640, 480, 1); android.graphics.Canvas c = new android.graphics.Canvas(m.createGraphics()); v().onDraw(c); if (c.off.length() > 0 || !all(c.said).contains(far[i].replace(" ", "").replace("\n", ""))) bad += far[i] + " " + c.off + c.said + "; "; else screen(n + "-narrow" + i); }
            v().list = null; ok("  the longest messages beside a list too", bad.length() == 0 || say(bad)); quit();
        }
        String n = new String(java.nio.file.Files.readAllBytes(java.nio.file.Paths.get("card/A7BOXES/SCREEN.TXT"))); ok("notes for the camera test", n.contains("language: Android en_US, at first en, menu japanese, now ja\n") && n.contains("language: Android ja_JP, at first ja, menu null, now ja\n"));
        v().rows = new String[0]; v().subs = v().rows; v().news = "あ".repeat(40) + "。RAW「" + "い".repeat(30) + "」です Portra 400"; String s = screen("wrap"); ok("Japanese breaks anywhere, but keeps signs and RAW together", s.replace("\n", "").equals(v().news) && !s.contains("\n。") && !s.contains("「\n") && s.contains("RAW") || say(s));
        start("en_US", "english", ""); quit();
    }
    /** a page's picture; fails if a text on it is cut short. In another language also if an English text is left on it */
    static void page(int l, String n) throws Exception {
        for (String x : screen(Lang.ANDROID[l] + "-" + n).split("\n")) {
            boolean end = false; for (String[][] t : new String[][][] { TextEn.T, TextJa.T, TextVi.T }) for (String[] k : t) end |= k[1].endsWith("...") && (k[1].endsWith(x) || x.length() > 6 && k[1].endsWith(x.substring(x.length() - 6))); if (x.endsWith("...") && !end) { ok(Lang.ANDROID[l] + " " + n + ": cut short: " + x, false); }
            if (l > 0) for (String[] k : TextEn.T) if (x.length() > 3 && x.equals(k[1]) && !Lang.in(l, k[0]).equals(x)) ok(Lang.ANDROID[l] + " " + n + ": still English: " + x, false);
        }
    }
    /** every page and the messages that matter, by the same keys in each language. Gives what the tool was told and what was chosen */
    static String pages(int l) throws Exception {
        String did = ""; in = null; gr = gfail = null; gnote = ""; code = 0; extra = ""; lookOn = "none"; Fake f = new Fake(); BoxSettings.store = f; f.use(255, 1, 0, 0, 0); for (int i = 0; i < 6; i++) android.content.SharedPreferences.put("box" + (i + 1), Looks.CODES[new int[] { 1, 2, 3, 17, 19, 0 }[i]]);
        start("en_US", Lang.MENU[l], ""); page(l, "start"); key(OK); page(l, "boxes"); plain = " without toning"; key(D, OK, D, D, D, OK); page(l, "list-toning"); plain = ""; key(U, U, U, U, U, OK); page(l, "list-own"); did += box(1) + " "; key(D, D, D, D, D, OK, L);
        hold = 300; key(U, U); raw(OK); while (!last.startsWith("install")) Thread.sleep(5); page(l, "installing"); hold = 0; idle(); did += last + " "; page(l, "installed"); key(OK, U, OK); page(l, "already"); key(D, OK, D, D, OK, L); page(l, "changed"); key(M); page(l, "start-changed"); key(OK, U, OK); page(l, "start-installed"); did += last + " ";
        key(M); did += a.done + " "; quit(); start("en_US", Lang.MENU[l], null); key(D, D, D, OK); page(l, "check"); key(M);
        code = 1; key(U, U, U, OK, U, U, OK, D, OK, L); while (v().row != 6) key(D); key(OK); page(l, "refused"); did += (v().alert != null) + " "; key(OK, M); code = 0;
        extra = "= FAIL  the camera's colours are not settled; nothing changed. Wait a few seconds and try again. If it stays so, take the battery out for a minute.\n= Note: box 2 could not be set. Set it to Standard, sharpness -2 yourself.\n"; key(D, D, D); while (v().row != 4) key(D); key(OK); page(l, "two-problems"); if (l > 0) ok(Lang.ANDROID[l] + ": the tool's messages are translated, and say battery out", v().alert.contains(l == 1 ? "バッテリーを抜いて1分" : "tháo pin ra trong một phút") && !v().alert.contains("settled") && !v().alert.contains("yourself")); key(OK); extra = "";
        extra = "= DIFF  hook code intact\n"; quit(); start("en_US", Lang.MENU[l], null); page(l, "other-version"); did += (v().alert != null) + " "; extra = ""; key(OK); quit(); start("en_US", Lang.MENU[l], null); refuse = "the camera's colours are not settled; nothing changed. If it stays so, take the battery out for a minute."; key(U); while (v().row != 0) key(U); key(OK, OK); until(); page(l, "preview-refused"); refuse = null; key(OK, D, OK); page(l, "not-shown"); key(M, M);
        did += order.length() + " " + grainPages(l); com.sony.scalar.hardware.CameraEx.gone = true; quit(); start("en_US", Lang.MENU[l], null); page(l, "no-live-picture"); com.sony.scalar.hardware.CameraEx.gone = false; return did;
    }
    /** the row Grain and all it can say */
    static String grainPages(int l) throws Exception {
        in = null; gr = null; quit(); start("en_US", Lang.MENU[l], null); order = ""; key(D, D, OK); page(l, "grain-off"); key(OK); page(l, "grain-later"); key(U, U, OK, U, OK); key(D, D); hold = 900;
        raw(OK); page(l, "grain-turning-off"); idle(); raw(OK); page(l, "grain-turning-on"); idle(); hold = 0; page(l, "grain-on");
        gfail = "the grain in the camera is from another version, or damaged: take the battery out for a minute; nothing written"; key(OK); page(l, "grain-not-off"); if (l > 0) ok(Lang.ANDROID[l] + ": the grain tool's messages are translated", v().alert.contains(l == 1 ? "バッテリーを抜いて1分" : "tháo pin ra trong một phút") && !v().alert.contains("version")); key(OK); page(l, "grain-left"); gr = null; key(OK); page(l, "grain-not-on"); key(OK); page(l, "grain-missing");
        gfail = "not fully removed: pull the battery"; key(D, D, OK); page(l, "grain-stays"); key(OK); gfail = "the grain file is missing or damaged; nothing changed"; key(U, U, U, U, OK, U, OK); page(l, "grain-failed"); key(OK, M); gfail = null; key(OK, U, OK);
        gnote = "= Note: the grain file has moved, install again\n"; quit(); start("en_US", Lang.MENU[l], null); page(l, "grain-moved"); gnote = "";
        key(OK); for (int i = 0; i < 26; i++) { v().list = Lang.looks(); v().at = v().tick = i; key(OK); page(l, "about"); shot--; key(L); } key(M); return order;
    }
    static boolean say(String s) { System.out.println(s); return false; }
    static void until() throws Exception { for (int i = 0; i < 1000 && f("pre") != null; i++) Thread.sleep(5); Thread.sleep(50); }
    public static void main(String[] x) throws Exception {
        if (x.length > 0) dir = x[0]; if (Integer.getInteger("lang") != null) { int l = Integer.getInteger("lang"); shot = 100 * (l + 1); String did = pages(l); java.nio.file.Files.write(java.nio.file.Paths.get("did"), did.getBytes()); ok("the pages in " + Lang.ANDROID[l] + ": nothing cut short", true); System.exit(0); }
        boxes(); live(); BoxSettings.store = new Fake(); android.hardware.Camera.log = "";
        open(); ok("opening only checks, then the live picture comes", last.equals("status") && held() == 1 && android.hardware.Camera.log.equals("on ")); key(D, D, D, OK); ok("after Check the live picture is back", held() == 1 && android.hardware.Camera.log.endsWith("off on ")); key(M, U, U, U); ok("  nothing installed: said", screen("start").contains("Choose looks\nDevelop a RAW\nGrain\nWith the looks\nCheck\nRemove looks\nQuit\nLooks: not installed"));
        key(OK); ok("Choose looks: six boxes and Install", screen("boxes-not-installed").startsWith("Box 1\nPortra 400\nBox 2\nReggie Portra\nBox 3\nGold 200\nBox 4\nNineties\nBox 5\nTeal Orange\nBox 6\nSony's own\nInstall\nNot installed yet\n"));
        key(U); ok("up from box 1: Install", v().row == 6); key(OK); ok("  centre installs the first five looks, without any change", last.equals("install 1,2,3,17,19,0") && news().contains("Installed. Now pick your box once")); ok("  the boxes were set", BoxSettings.store.read(0x107075c) == 1 && BoxSettings.store.read(0x1070a1b) == 255); ok("  back on the start page, with the live picture", home() && screen("installed").contains("Installed. Now pick") && held() == 1); key(OK, U); ok("  the row says so", screen("installed-row").contains("Install\nInstalled\n"));
        last = ""; key(OK); ok("  again: nothing to do", last.equals("") && news().contains("Already installed")); key(R); ok("right on Install does nothing", v().list == null && last.equals(""));
        key(D, D, D, R); ok("box 3, right: the list, at that box's look", v().row == 2 && v().at == 3 && v().tick == 3 && news().equals("Box 3: Gold 200, sharpness 0, light grain") && pics.endsWith("3 ")); screen("list");
        key(D, D); ok("scrolling changes nothing", ((int[]) f("look"))[2] == 3 && v().tick == 3 && !screen("list-scrolled").contains("waiting")); key(OK); ok("centre: the box gets it, the list stays", ((int[]) f("look"))[2] == 5 && v().list != null && v().tick == 5 && news().contains("Box 3: Kodachrome 64")); ok("  the box is marked", !screen("list-applied").contains("...") && screen().contains("Box 3 *\nKodachrome 64") && screen().contains("Install\n1 change\n"));
        key(OK, U, U, U, U, U, U, U); ok("up past the top goes round to the last look", v().at == Looks.NAMES.length - 2 && screen("list-end").contains("Acros Red")); v().at = 1; for (int i = 1; i < 9; i++) a.dispatchKeyEvent(new KeyEvent(0, U, i)); ok("  held down it stops at the top", v().at == 0);
        key(L); ok("left: back to the boxes, cursor's look not taken", v().list == null && ((int[]) f("look"))[2] == 5); key(L); ok("  left again stays on the page", (Boolean) f("choosing"));
        key(635, 635, 634, 522, 525, 528, 523); ok("wheel and dials move too", v().row == 5); key(634); key(OK, 522, 522, 523); ok("  the wheel scrolls the list as well", v().at == look5() + 1); key(523, OK, M); ok("same look again: no change", screen().contains("Install\n1 change\n")); key(D, D); last = ""; key(OK); ok("Install takes the change", last.equals("install 1,2,5,17,19,0") && home());
        key(OK, U, U, OK, D, OK, M); ok("MENU closes the list", v().list == null && (Boolean) f("choosing")); key(M); ok("MENU again: start page, choice kept for later", !(Boolean) f("choosing") && !a.done && screen("kept").contains("1 change kept, not installed yet."));
        quit(); ok("leaving lets the camera go", held() == 0); open(); ok("opened again: still waiting", screen().contains("Looks installed, 1 change waiting")); key(OK); ok("  in the row too", screen().contains("Box 6 *\nPortra 400") && screen().contains("1 change\n")); key(U, OK); ok("  and installs", last.equals("install 1,2,5,17,19,1"));
        in = null; quit(); open(); key(OK, U); ok("after a battery change: Install offered, with the same choice", screen().contains("Not installed yet") && !screen().contains("*")); key(OK); ok("  one press puts it back", last.equals("install 1,2,5,17,19,1") && home());
        extra = "= Box 2: Reggie Portra (the menu language changed: choose Install looks again for the name)\n"; quit(); open(); ok("names gone after a language change: said", screen().contains("but Install is needed")); key(OK, U); ok("  Install offered", screen().contains("Needed again")); extra = ""; last = ""; key(OK); ok("  and works", last.startsWith("install") && home());
        for (int i = 0; i < 4; i += 3) { moved = i; quit(); open(); ok("  as the camera reported it, from box " + (i + 1) + ": needed again, not \"not installed\"", screen().contains("but Install is needed")); key(OK, U); ok("    also in Choose looks", screen().contains("Install\nNeeded again\n") && !screen().contains("*")); last = ""; key(OK); ok("    Install puts it right", last.startsWith("install") && home()); }
        key(D, D, D, OK); ok("Check: a new report, shown", last.equals("status") && screen().contains("Saved to the card") && screen().contains("Film grain\nHook: INSTALLED\n") && v().text != null && screen("check").contains("Box 3: Kodachrome 64\n")); ok("  the live picture is behind it", held() == 1); key(M); ok("  MENU closes it", v().text == null && !a.done);
        StringBuilder b = new StringBuilder(); for (int i = 0; i < 30; i++) b.append("= OK    line " + i + "\n"); extra = b.toString(); key(OK); ok("long report: starts at the top", !screen().contains("line 29")); for (int i = 0; i < 20; i++) key(D); ok("  down shows the end, and stops there", screen("check-end").contains("line 29") && screen().contains("Saved to the card")); key(U); ok("  up goes back at once", !screen().contains("Saved to the card")); key(L); extra = "";
        code = 1; key(U, U, U, OK, OK, D, D, OK, L, U); ok("  at Install", v().row == 6); key(OK); ok("install refused: stays on the screen until centre", v().alert != null && screen("problem").contains("checks did not pass") && screen().contains("Saved to the card: A7BOXES/LOG") && screen().contains("Centre: OK")); key(D, L, R); ok("  other keys do not close it", v().alert != null); key(OK); ok("  centre does", v().alert == null && (Boolean) f("choosing")); code = 0; key(M);
        extra = "= DIFF  hook code intact\n"; quit(); open(); ok("another version's looks in the camera: battery out", v().alert.contains("another version") && v().alert.contains("battery out")); extra = ""; key(M); ok("  MENU closes the panel only", v().alert == null && !a.done);
        key(D, D, D, D, OK); ok("Remove looks", last.equals("remove") && screen().contains("Looks removed.")); ok("  live picture back", held() == 1);
        android.hardware.Camera.log = ""; a.dispatchKeyEvent(new KeyEvent(0, S1, 0)); a.dispatchKeyEvent(new KeyEvent(0, S1, 1)); a.dispatchKeyEvent(new KeyEvent(1, S1, 0)); ok("half-press focuses once, and lets go", android.hardware.Camera.log.equals("af af- "));
        last = ""; key(SH, 532); ok("shutter and AEL do nothing", last.equals("") && !a.done && android.hardware.Camera.log.equals("af af- "));
        hold = 300; key(U); raw(OK); ok("while the tool runs: the camera is let go", held() == 0); raw(M, D, OK); ok("  keys do nothing, MENU does not quit", !a.done && v().row == 3); a.onPause(); a.onResume(); ok("  leaving and coming back does not open it either", held() == 0); idle(); ok("  then it comes back", held() == 1); hold = 0; key(M);
        quit(); android.hardware.Camera.refuse = 2; open(); ok("live picture refused at first: asked again", android.os.Handler.late.size() == 1); android.os.Handler.late.remove(0).run(); android.os.Handler.late.remove(0).run(); ok("  until it comes", android.hardware.Camera.log.endsWith("on ") && android.os.Handler.late.isEmpty());
        android.view.SurfaceView.last.go(); android.view.SurfaceView.last.come(); ok("screen gone and back: live picture starts again", android.hardware.Camera.log.endsWith("off on "));
        quit(); android.view.SurfaceHolder s1 = android.view.SurfaceView.last; android.hardware.Camera.refuse = 8; open(); s1 = android.view.SurfaceView.last; for (int i = 0; i < 7; i++) android.os.Handler.late.remove(0).run();
        ok("refused for 2 seconds: a new camera on a new screen", android.view.SurfaceView.last != s1 && held() == 1 && android.hardware.Camera.log.endsWith("on ") && android.os.Handler.late.isEmpty());
        quit(); android.hardware.Camera.refuse = 99; open(); int n24 = 1; while (!android.os.Handler.late.isEmpty()) { android.os.Handler.late.remove(0).run(); n24++; } ok("refused for good: said, and no end of asking", n24 == 22 && screen().contains("No live picture") && held() == 1); android.hardware.Camera.refuse = 0;
        android.hardware.Camera.refuse = 0; quit(); looks(); quit(); back(); quit(); grains();
        quit(); com.sony.scalar.hardware.CameraEx.gone = true; open(); ok("no camera: said, menus work", screen().contains("No live picture")); key(OK, OK); ok("  the list opens", v().list != null); com.sony.scalar.hardware.CameraEx.gone = false;
        key(M, M); quit(); android.content.SharedPreferences.put("box2", "gone"); open(); key(OK); ok("an unknown saved look counts as none", screen().contains("Box 2\nSony's own"));
        for (int i = 0; i < 6; i++) { v().row = i; key(OK); while (v().at != 0) key(U); key(OK, L); } last = ""; key(D, OK); ok("no look in any box: not sent, and said", v().row == 6 && last.equals("") && news().contains("Remove looks"));
        key(M, M); ok("MENU on the start page quits", a.done); quit(); ok("the tool never ran while the app held the camera", !twice && held() == 0); ok("  nor anything else during a preview", !both && alive == 0);
        String n = new String(java.nio.file.Files.readAllBytes(java.nio.file.Paths.get("card/A7BOXES/SCREEN.TXT"))); ok("notes for the camera test", n.contains("== screen 640 x 480, density 1.0") && n.contains(" ms, refused 2") && n.contains(" new camera at ") && n.contains(" given up after 24") && n.contains("camera not opened") && n.contains(" 525:1") && n.contains("preview: ready in ") && n.matches("(?s).* 5 in \\d+ ms;.*"));
        lang();
        System.out.println("UI PASS"); System.exit(0);
    }
}
E
mkdir -p src card files; cp "$S"/src/com/a7boxes/*.java src/
# the shell and the library are the camera's: put the pretend ones in
sed -i 's/static native void nativeExec(String command) throws IOException;/static void nativeExec(String command) { Ui.shell(command); }/; s/System.loadLibrary("a7bridge");//' src/BoxesActivity.java src/Preview.java
grep -q 'Ui.shell' src/BoxesActivity.java
javac -nowarn -Xlint:none -encoding UTF-8 -d o $(find android com -name '*.java') src/*.java
# the pages in each language beside the long test, each in its own folder
P=; for l in 0 1 2; do mkdir -p l$l/files l$l/card; (cd l$l; exec timeout 100 java -Djava.awt.headless=true -Dlang=$l -cp ../o com.a7boxes.Ui $SHOTS > out 2>&1) & P="$P $!"; done
r=0; timeout 100 java -Djava.awt.headless=true -cp o com.a7boxes.Ui $SHOTS || r=1; for p in $P; do wait $p || r=1; done; cat l?/out
if cmp l0/did l1/did && cmp l0/did l2/did && grep -q "install 1,5" l0/did; then echo "PASS keys do the same in every language"; else echo "FAIL keys do the same in every language"; head l?/did; r=1; fi
exit $r
