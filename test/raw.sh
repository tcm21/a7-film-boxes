#!/bin/bash
# The page "Develop a RAW" on the PC, with stand-ins for Android, Sony's classes and the camera's shell. Run on Linux or in WSL.
# raw.sh [folder for pictures of the screen [a JPEG to use as the photo]]
set -e
S=$(cd "$(dirname "$0")/.."; pwd); D=$(mktemp -d); trap 'rm -rf "$D"' EXIT; cd "$D"; mkdir files
w(){ mkdir -p "$(dirname "$1")"; cat > "$1"; }
w android/os/Bundle.java <<<'package android.os; public class Bundle {}'
w android/os/Environment.java <<<'package android.os; public class Environment { public static java.io.File getExternalStorageDirectory(){ return new java.io.File("card"); } }'
w android/os/SystemClock.java <<<'package android.os; public class SystemClock { public static long elapsedRealtime(){ return System.currentTimeMillis(); } }'
w android/content/SharedPreferences.java <<<'package android.content; public class SharedPreferences { static final java.util.HashMap<String,String> M=new java.util.HashMap<String,String>(); public static class Editor { public Editor putString(String a,String b){ M.put(a,b); return this; } public boolean commit(){ return true; } } public Editor edit(){ return new Editor(); } public String getString(String a,String d){ return M.containsKey(a)?M.get(a):d; } public static void put(String a,String b){ M.put(a,b); } }'
w android/view/KeyEvent.java <<<'package android.view; public class KeyEvent { public static final int ACTION_DOWN=0, ACTION_UP=1; int a,s,r; public KeyEvent(int a,int s,int r){ this.a=a; this.s=s; this.r=r; } public int getAction(){ return a; } public int getScanCode(){ return s; } public int getRepeatCount(){ return r; } }'
w android/app/Activity.java <<<'package android.app; public class Activity extends android.content.Context { protected void onResume(){} protected void onPause(){} public android.content.res.Resources getResources(){ return new android.content.res.Resources(); } public static final int MODE_PRIVATE=0; public boolean done; protected void onCreate(android.os.Bundle b){} public void setContentView(android.view.View v){} public boolean dispatchKeyEvent(android.view.KeyEvent e){ return false; } protected void onDestroy(){} public android.content.ContentResolver getContentResolver(){ return new android.content.ContentResolver(); } public void finish(){ done=true; } public void runOnUiThread(Runnable r){ r.run(); } public android.content.SharedPreferences getSharedPreferences(String n,int m){ return new android.content.SharedPreferences(); } public java.io.File getFilesDir(){ return new java.io.File("files").getAbsoluteFile(); } public String getPackageCodePath(){ return "/data/app/com.a7boxes-1.apk"; } public android.content.AssetManager getAssets(){ return new android.content.AssetManager(); } }'
w android/content/AssetManager.java <<<'package android.content; public class AssetManager { public java.io.InputStream open(String s){ return new java.io.ByteArrayInputStream(new byte[9]); } public android.content.res.AssetFileDescriptor openFd(String s){ return new android.content.res.AssetFileDescriptor(); } }'
. "$S/test/stubs.sh"
w com/a7boxes/T.java <<'E'
package com.a7boxes;
import android.view.KeyEvent; import com.sony.scalar.graphics.*; import com.sony.scalar.provider.AvindexStore.Images.Media; import com.sony.scalar.graphics.imagefilter.ScaleImageFilter; import java.io.*; import java.util.*;
public class T {
    static BoxesActivity a;
    static final int U = 103, D = 108, L = 105, R = 106, OK = 232, SH = 518, M = 514;
    /* the camera's shell and the tool: runs what the app sends, as a7boxes raw does */
    static volatile String on = "none", cmd; static List<String> sent = Collections.synchronizedList(new ArrayList<String>()); static volatile int drop, slow; static volatile String refuse, back = "= OK    the camera is as before\n";
    static volatile String tone = "";
    static void shell(final String c) {
        sent.add(c); if (drop > 0) { drop--; return; }
        new Thread() { public void run() { try {
            String[] q = c.split("'"); String[] w = q[2].trim().split(" "); String go = q[3].substring(8), res = q[5].substring(8);
            if (!w[0].equals("raw") && !w[0].equals("pair")) throw new Error(c); cmd = w[0];
            Thread.sleep(slow); FileOutputStream o = new FileOutputStream(res, true);
            if (refuse != null) { o.write(("= FAIL  " + refuse + "\nA7EXIT=1\n").getBytes()); return; }
            if (!new File(go + "l").createNewFile()) { o.write("= FAIL  already started, or no room; nothing changed\nA7EXIT=1\n".getBytes()); return; }
            on = w[1]; o.write((tone + "= RAW READY  x\n").getBytes()); while (!new File(go).exists()) Thread.sleep(5);
            on = "none"; o.write((back + "A7EXIT=0\n").getBytes());
        } catch (Exception e) { e.printStackTrace(); } } }.start();
    }
    static Object f(Object o, String n) throws Exception { java.lang.reflect.Field x = o.getClass().getDeclaredField(n); x.setAccessible(true); return x.get(o); }
    static Object f2(Object o, String n) throws Exception { java.lang.reflect.Field x = Thumbs.class.getDeclaredField(n); x.setAccessible(true); return x.get(o); }
    /** the five numbers down from n, as the bytes they were made of */
    static String m5(int n) { String s = ""; for (int i = 0; i < 5; i++) s += (byte) (n - i) + " "; return s; }
    static RawPage page() throws Exception { return (RawPage) f(a, "raw"); }
    static void idle() throws Exception { while ((Boolean) f(a, "busy") || page() != null && (Boolean) f(page(), "busy")) Thread.sleep(5); Thread.sleep(60); }
    static MenuView v() throws Exception { return (MenuView) f(a, "v"); }
    static android.graphics.Canvas c; static int shot; static String dir = "";
    /** everything written on the screen; fails if anything is drawn past its edge */
    static String screen(String name) throws Exception {
        java.awt.image.BufferedImage m = new java.awt.image.BufferedImage(640, 480, 1); c = new android.graphics.Canvas(m.createGraphics()); v().onDraw(c);
        if (name != null && dir.length() > 0) javax.imageio.ImageIO.write(m, "png", new File(dir, "raw-" + ++shot + "-" + name + ".png"));
        if (c.off.length() > 0) { System.out.println("FAIL drawn past the edge: " + c.off); System.exit(1); }
        String s = ""; for (String x : c.said) s += x + "\n"; return s;
    }
    static String menu() throws Exception { idle(); return screen(null); }
    static String out() throws Exception { idle(); return v().alert != null ? "! " + v().alert : String.valueOf(v().news); }
    static android.graphics.Bitmap pic() throws Exception { menu(); return c.photo; }
    static boolean at(int l, int t, int r, int b) throws Exception { menu(); return Math.round(c.at.l) == l && Math.round(c.at.t) == t && Math.round(c.at.r) == r && Math.round(c.at.b) == b; }
    static boolean showing() throws Exception { return (Boolean) f(page(), "showing"); }
    /** goes to a row of the sidebar, closing a list or panel first */
    static void row(int n) throws Exception { idle(); if (v().alert != null) key(OK); if (v().list != null) key(L); while (v().row != n) key(v().row < n ? D : U); }
    static void in(int row, int n) throws Exception { row(row); key(OK); while (v().at != n) key(v().at < n ? D : U); }
    static void pick(int n) throws Exception { in(0, n); key(OK); }
    /** a RAW file as the A7 writes it, as far as the thumbnail goes; its JPEG starts with "id" */
    static void arw(String name, int id, int mark) throws Exception {
        java.nio.ByteBuffer b = java.nio.ByteBuffer.allocate(300).order(java.nio.ByteOrder.LITTLE_ENDIAN);
        b.putInt(0x2a4949).putInt(20); b.position(20); b.putShort((short) 2).putShort((short) 0x112).putShort((short) 3).putInt(1).putInt(mark).putShort((short) 0x201).putShort((short) 4).putInt(1).putInt(9999).putInt(80);
        b.position(80); b.putShort((short) 2).putShort((short) 0x201).putShort((short) 4).putInt(1).putInt(200).putShort((short) 0x202).putShort((short) 4).putInt(1).putInt(50).putInt(0); b.put(200, (byte) id);
        File f = new File("card/DCIM/100MSDCF/" + name); f.getParentFile().mkdirs(); FileOutputStream o = new FileOutputStream(f); o.write(b.array()); o.close();
    }
    /** the thumbnails on the screen, once they are all there */
    static String tiny(int n) throws Exception { long e = System.currentTimeMillis() + 3000; do { Thread.sleep(20); screen(null); } while (c.tiny.split(" ").length < n && System.currentTimeMillis() < e); return c.tiny; }
    /** another look than the last: 3 is Gold 200, 4 is Ultramax 400 */
    static int k = 3; static void dev() throws Exception { k = 7 - k; in(1, k); key(OK); }
    static void save() throws Exception { row(2); key(OK); }
    static void drop() throws Exception { row(1); key(M); }
    static void key(int... k) throws Exception { for (int s : k) { idle(); a.dispatchKeyEvent(new KeyEvent(0, s, 0)); a.dispatchKeyEvent(new KeyEvent(1, s, 0)); } idle(); }
    static void ok(String n, boolean c) throws Exception { System.out.println((c ? "PASS " : "FAIL ") + n); if (!c) { System.out.println(menu() + "\n--\n" + out() + "\nrow " + v().row + " at " + v().at + " tick " + v().tick + "\n" + sent + "\nlive " + OptimizedImage.live); System.exit(1); } }
    /** without waiting for the work to end */
    static void ok2(String n, boolean c) { System.out.println((c ? "PASS " : "FAIL ") + n); if (!c) System.exit(1); }
    /** a page's picture; fails if a text on it is cut short, or if an English text is left on it in another language */
    static void page(int l, String n) throws Exception {
        for (String x : screen(Lang.ANDROID[l] + "-" + n).split("\n")) {
            if (x.endsWith("...") && x.length() < 40) { boolean end = false; for (String[][] t : new String[][][] { TextEn.T, TextJa.T, TextVi.T }) for (String[] k : t) end |= k[1].endsWith(x.length() > 6 ? x.substring(x.length() - 6) : x); if (!end) ok2(Lang.ANDROID[l] + " " + n + ": cut short: " + x, false); }
            if (l > 0) for (String[] k : TextEn.T) if (x.length() > 3 && x.equals(k[1]) && !Lang.in(l, k[0]).equals(x)) ok2(Lang.ANDROID[l] + " " + n + ": still English: " + x, false);
        }
    }
    static String report() throws Exception { return !new File("card/A7BOXES/RAW.TXT").exists() ? "" : new String(java.nio.file.Files.readAllBytes(java.nio.file.Paths.get("card/A7BOXES/RAW.TXT")), "UTF-8"); }
    /** the page in one language: develop, save, and what can go wrong. Gives what happened, and the report without its times */
    static String pages(int l) throws Exception {
        android.content.res.Configuration.tells = new Locale(Lang.ANDROID[l], ""); int had = report().length(), s0 = JpegExporter.saves; String did = ""; back = "= OK    the camera is as before\n"; tone = ""; refuse = null; drop = slow = 0; JpegExporter.code = 0; JpegExporter.adds = null; Media.M.clear(); Media.refuse = false; android.content.SharedPreferences.put("raw", "gold200");
        arw("DSC00006.ARW", 16, 1); arw("DSC00007.ARW", 17, 1); arw("DSC00004.ARW", 14, 6); open(row("avindex://b", 6, 0, 1, "20261227110000"), row("avindex://c", 7, 1, 1, "20261227120000"), row("avindex://d", 4, 0, 1, "20261227090000")); page(l, "photo"); key(OK); tiny(3); page(l, "photos"); key(OK, OK); page(l, "looks");
        slow = 300; a.dispatchKeyEvent(new KeyEvent(0, OK, 0)); page(l, "developing"); slow = 0; idle(); page(l, "developed"); did += showing() + " "; key(L); page(l, "save"); JpegExporter.adds = row("avindex://n", 8, 1, 0, "20261227120000"); key(OK); page(l, "saved"); did += showing() + " " + (JpegExporter.saves - s0) + " "; key(OK); page(l, "saved-already");
        tone = "  split toning: not in, as no box has a look with it\n"; in(1, 5); key(OK); page(l, "no-toning"); key(L); page(l, "no-toning-save"); tone = ""; key(M); page(l, "dropped"); did += showing() + " "; key(D, D); row(2); key(OK); page(l, "look-first");
        in(1, 3); back = "= FAIL  the player still takes the RAW first: take the battery out for a minute\n"; key(OK); page(l, "battery"); did += (v().alert != null) + " "; if (l > 0) ok2(Lang.ANDROID[l] + ": battery out is said", v().alert.contains(l == 1 ? "バッテリーを抜いて1分" : "tháo pin ra trong một phút")); key(OK); back = "= FAIL  the camera's own colours are not fully put back\n"; in(1, 4); key(OK); page(l, "own-look"); did += (v().alert != null) + " "; key(OK); back = "= OK    the camera is as before\n";
        in(1, 3); refuse = "the camera's colours are not settled; nothing changed. Wait a few seconds and try again. If it stays so, take the battery out for a minute."; key(OK); page(l, "refused"); did += (v().alert != null) + " "; refuse = null; key(OK); in(1, 3); key(OK); JpegExporter.code = 3; key(L, OK); page(l, "card-full"); did += (v().alert != null) + " "; JpegExporter.code = 0; key(OK);
        pick(2); in(1, 3); key(OK); Media.refuse = true; JpegExporter.adds = row("avindex://m", 10, 1, 0, "20261227090000"); key(L, OK); page(l, "on-its-side"); Media.refuse = false; key(M, M, M); a.onPause(); a.onDestroy(); open(); page(l, "no-photos"); key(M); a.onPause(); a.onDestroy();
        String r = report().substring(had); if (!r.matches("\\p{ASCII}*")) ok2("report in English: " + r, false); return did + r.replaceAll("\\d+ ms", "ms");
    }
    static Object[] row(String id, int n, int j, int raw, String t) { return new Object[] { id, 100, n, j, raw, t, (long) n }; }
    static void open(Object[]... r) throws Exception { android.database.Cursor.rows = r; a = new BoxesActivity(); a.onCreate(null); a.onResume(); android.view.SurfaceView.last.come(); idle(); int h = com.sony.scalar.hardware.CameraEx.held; key(D, OK); ok("page opened: the live picture was on, and the camera is let go", h == 1 && com.sony.scalar.hardware.CameraEx.held == 0); }
    public static void main(String[] arg) throws Exception {
        if (arg.length > 0) dir = arg[0]; if (arg.length > 1) android.graphics.Canvas.real = javax.imageio.ImageIO.read(new File(arg[1]));
        if (Integer.getInteger("lang") != null) { int l = Integer.getInteger("lang"); shot = 100 * (l + 1); String did = pages(l); try (FileWriter w = new FileWriter("did")) { w.write(did); } ok2("the page in " + Lang.ANDROID[l] + ": nothing cut short, the report in English", true); System.exit(0); }
        final String[] at = { null }; OptimizedImageFactory.during = new Runnable() { public void run() { at[0] = on; } };
        arw("DSC00006.ARW", 16, 1); arw("_DSC0007.ARW", 17, 1); arw("DSC00004.ARW", 14, 6); open(row("avindex://b", 6, 0, 1, "20261227110000"), row("avindex://c", 7, 1, 1, "20261227120000"), row("avindex://d", 4, 0, 1, "20261227090000"), row("avindex://a", 5, 1, 0, "20261227100000"));
        ok("page: newest RAW, small picture over the whole width", menu().startsWith("100-00007\nPhoto 1 of 3\nLook\nChoose\nSave as JPEG\nChoose a look first\n") && out().equals("100-00007, RAW & JPEG") && pic().thumb && at(0, 27, 640, 454)); screen("photo"); ok("  nothing developed yet", sent.isEmpty() && OptimizedImageFactory.asked == null);
        key(D, D, OK); ok("Save before a look is chosen: said", out().equals("Choose a look first.") && JpegExporter.saves == 0); key(U, U, L); ok("left in the sidebar does nothing", page() != null && v().list == null);
        int reads = Media.reads; key(OK); ok("Photo: the list on black, with thumbnails from the files", v().list.length == 3 && v().at == 0 && menu().contains("100-00004\nRAW\n") && menu().contains("100-00007\nRAW & JPEG\n") && c.photo == null && tiny(3).equals("17 16 14r ")); screen("photos"); key(635, 635, 634); ok("  the wheel moves the cursor; no photo is read or taken", v().at == 1 && menu().contains("Photo 1 of 3") && c.photo == null && Media.reads == reads);
        a.dispatchKeyEvent(new KeyEvent(0, 516, 0)); ok("  half-press leaves the thumbnails", screen(null).contains("100-00006") && c.tiny.length() > 0); a.dispatchKeyEvent(new KeyEvent(1, 516, 0)); key(L); ok("  left: the photo stays as it was", v().list == null && v().row == 0 && menu().startsWith("100-00007\n") && pic().from == 7); key(OK, D);
        key(OK); ok("  centre takes it and goes to Look", v().list == null && v().row == 1 && menu().startsWith("100-00006\nPhoto 2 of 3\n") && out().equals("100-00006, RAW") && pic().thumb && pic().from == 6 && pic().w == 640 && !android.graphics.Bitmap.on.equals("main")); key(R); ok("right: the looks, the first time at Portra 400", v().list == Looks.NAMES && v().at == 1 && v().tick == -1 && sent.isEmpty()); key(D, 525); ok("  moving develops nothing", v().at == 3 && sent.isEmpty());
        key(OK); ok("centre: developed while look 3 is on, and shown", "3".equals(at[0]) && "avindex://b".equals(OptimizedImageFactory.asked) && !pic().thumb && at(0, 27, 640, 454) && v().tick == 3 && v().list != null && out().equals("Gold 200\nNot saved yet. To save it: left, then centre.")); screen("developed");
        ok("  look off again, nothing saved, one picture held", on.equals("none") && JpegExporter.saves == 0 && OptimizedImage.live == 1); ok("  made small first", JpegExporter.lastW == 720 && pic().sample == 1);
        key(OK); ok("centre once more: not developed again", sent.size() == 1 && out().startsWith("Not saved yet"));
        a.dispatchKeyEvent(new KeyEvent(0, 516, 0)); ok("half-press held: only the photo", screen("bare").equals("") && c.photo != null); a.dispatchKeyEvent(new KeyEvent(1, 516, 0)); ok("  let go: the menus are back", menu().startsWith("100-00006"));
        key(SH); ok("the shutter saves nothing", JpegExporter.saves == 0); key(L); ok("left: straight to Save", v().list == null && v().row == 2 && menu().contains("Look\nGold 200\nSave as JPEG\nNot saved yet\n") && out().contains("Centre saves this picture")); screen("save"); key(R); ok("  right does not save", JpegExporter.saves == 0);
        key(OK); ok("  centre: exactly that picture is saved, not developed again", JpegExporter.saves == 1 && sent.size() == 1 && out().contains("Saved: 100-00006 with Gold 200") && OptimizedImage.live == 0); ok("  a level photo is not marked", Media.turns == 0); ok("  the picture stays, marked as saved", !pic().thumb && menu().contains("Gold 200\nSave as JPEG\nSaved\n")); screen("saved");
        key(OK); ok("Save again: nothing, and said", JpegExporter.saves == 1 && out().contains("saved already")); key(U, OK, OK); ok("  the same look again: the same", sent.size() == 1 && out().contains("saved already"));
        key(D, OK); ok("another look of the same photo: developed from the RAW", sent.size() == 2 && "4".equals(at[0]) && out().startsWith("Ultramax 400\nNot saved")); key(U, U, OK); ok("  and another: the one before is dropped", "2".equals(at[0]) && OptimizedImage.live == 1 && JpegExporter.saves == 1); key(D, D, OK);
        in(0, 0); key(L); ok("looking through the photos keeps the developed picture", !pic().thumb && menu().contains("Look\nUltramax 400\n")); in(0, 1); key(OK); ok("  taking the same photo too", !pic().thumb); dev(); in(0, 0); ok("  and one that is not saved", showing()); key(OK); ok("other photo: dropped", menu().contains("Photo 1 of 3\nLook\nChoose\n") && pic().thumb && OptimizedImage.live == 0 && !showing()); ok("  so far no RAW & JPEG order", cmd.equals("raw"));
        k = 3; dev(); ok("RAW & JPEG: developed with the player's order", cmd.equals("pair") && "4".equals(at[0]) && "avindex://c".equals(OptimizedImageFactory.asked) && showing());
        drop(); back = "= FAIL  the player still takes the RAW first: take the battery out for a minute\n"; dev(); ok("player not put back: battery out, on a panel", out().startsWith("! ") && out().contains("battery out for a minute now") && !out().contains("may be wrong now")); screen("battery"); key(D); ok("  other keys do not close it", v().alert != null); key(M); ok("  MENU does, and only that", v().alert == null && page() != null && showing()); drop();
        back = "  the app did not say it was done\n" + back; dev(); ok("  also when it took too long", out().contains("too long") && out().contains("battery out for a minute now") && OptimizedImage.live == 0); back = "= OK    the camera is as before\n";
        pick(1); dev(); ok("only a RAW: the old order", cmd.equals("raw"));
        key(L, M); ok("MENU with a picture that is not saved: dropped, still on the page", page() != null && out().equals("Not saved.") && OptimizedImage.live == 0 && JpegExporter.saves == 1 && pic().thumb && menu().contains("Look\nChoose\n")); ok("  a level photo is not turned", pic().turned == 0);
        pick(2); ok("upright photo: small picture turned, beside the sidebar", menu().startsWith("100-00004") && pic().turned == 90 && at(266, 0, 586, 480)); dev(); ok("  and the developed one", !pic().thumb && pic().turned == 90 && at(266, 0, 586, 480)); screen("upright");
        JpegExporter.adds = row("avindex://n", 8, 1, 0, "20261227090000"); save(); ok("saved: says which photo it became", out().contains("Saved: 100-00004 with " + Looks.NAMES[k] + ", as photo 100-00008.") && !out().contains("on its side")); ok("  the new JPEG is marked upright, no other photo is", Media.M.toString().equals("{8=6}") && Media.turns == 1);
        JpegExporter.adds = row("avindex://m", 10, 1, 0, "20261227090000"); Media.refuse = true; dev(); save(); ok("cannot be marked: said", out().contains("as photo 100-00010") && out().contains("lies on its side") && Media.M.size() == 1); Media.refuse = false; Media.turns = 0; screen("side");
        JpegExporter.adds = row("avindex://m", 11, 1, 1, "20261227090000"); dev(); save(); ok("newest photo is not the app's (it has a RAW): left alone", Media.turns == 0 && out().contains("lies on its side"));
        android.database.Cursor.rows = Arrays.copyOf(android.database.Cursor.rows, 7); Media.M.put(12L, 6); JpegExporter.adds = row("avindex://m", 12, 1, 0, "20261227090000"); dev(); save(); ok("already marked: not turned again", Media.turns == 0); Media.M.remove(12L);
        dev(); save(); ok("no new photo in the list: said, none touched", Media.turns == 0 && out().contains("lies on its side")); pick(1);
        ScaleImageFilter.there = false; dev(); ok("no scaler in the camera: preview from the full picture", JpegExporter.lastW == 6000 && pic().sample == 8 && OptimizedImage.live == 1); drop(); ScaleImageFilter.there = true;
        RawPage.tryMs = 300; drop = 1; int n = sent.size(); dev(); ok("shell drops the command: asked again", sent.size() == n + 2 && showing()); drop();
        ok("a look without toning: no word about it", !out().contains("oning")); tone = "  split toning: not in, as no box has a look with it\n"; in(1, 5); key(OK); ok("Kodachrome 64 with no toning installed: no word on the screen, but in the report", showing() && out().startsWith("Kodachrome 64\nNot saved yet") && !out().contains("oning") && report().contains("split toning: not in")); key(L); ok("  nor before saving", v().row == 2 && !out().contains("oning"));
        tone = "  split toning: asked for\n"; in(1, 8); key(OK); ok("  with toning installed: not said", showing() && !out().contains("oning")); key(L); ok("  nor before saving", !out().contains("oning")); tone = ""; drop();
        slow = 500; dev(); ok("shell slow: only one works", showing()); Thread.sleep(600); ok("  and none stays on", on.equals("none")); drop(); slow = 0;
        dev(); drop = 4; dev(); ok("shell dead: said, nothing developed, the small picture is back", out().contains("! ") && out().contains("did not answer") && OptimizedImage.live == 0 && !showing() && pic().thumb && menu().contains("Look\nChoose\n") && v().tick == -1); drop = 0; RawPage.tryMs = 15000;
        refuse = "the camera's colours are not settled"; dev(); ok("tool refuses: its reason shown", out().contains("not settled") && OptimizedImage.live == 0); refuse = null;
        OptimizedImageFactory.fail = true; dev(); ok("camera refuses: said, look off", out().contains("refused") && on.equals("none")); OptimizedImageFactory.fail = false;
        back = "= FAIL  the camera's own colours are not fully put back\n"; dev(); ok("not put back: said", out().contains("may be wrong now")); drop();
        back = "  the app did not say it was done\n= OK    the camera is as before\n"; dev(); ok("took too long: not shown, not saved", out().contains("too long") && OptimizedImage.live == 0); back = "= OK    the camera is as before\n";
        OptimizedImage.w = 1616; OptimizedImage.h = 1080; dev(); ok("small picture: said", out().contains("only a small picture") && OptimizedImage.live == 0); OptimizedImage.w = 6000; OptimizedImage.h = 4000;
        JpegExporter.code = 3; dev(); save(); ok("save fails: code shown, and it is not called saved", out().contains("code 3") && OptimizedImage.live == 0 && !menu().contains("Saved\n") && pic().thumb); JpegExporter.code = 0; JpegExporter.fail = true; dev(); save(); ok("save refused: said", out().contains("no encode") && OptimizedImage.live == 0); JpegExporter.fail = false;
        dev(); JpegExporter.silent = true; Raws.waitMs = 300; save(); ok("save without an answer: said, picture kept", out().contains("Look in playback") && OptimizedImage.live == 1); JpegExporter.silent = false; OptimizedImage.live = 0;
        JpegExporter.mute = true; Raws.waitMs = 700; dev(); ok("preview without an answer: said", out().contains("did not answer")); JpegExporter.mute = false; OptimizedImage.live = 0; Raws.waitMs = 3000;
        in(1, k = 7 - k); slow = 300; a.dispatchKeyEvent(new KeyEvent(0, OK, 0)); ok2("no power save while developing", android.content.Context.apo.endsWith("NO ")); ok2("  said so, on the photo", screen("developing").replace('\n', ' ').contains("Do not switch off") && c.photo != null); a.dispatchKeyEvent(new KeyEvent(1, M, 0)); a.dispatchKeyEvent(new KeyEvent(0, L, 0)); a.dispatchKeyEvent(new KeyEvent(0, D, 0)); ok2("  keys do nothing, MENU neither", page() != null && v().list != null && v().at == k); slow = 0; idle(); ok("  allowed again after it", android.content.Context.apo.endsWith("NORMAL ") && showing());
        String kept = Looks.NAMES[k]; key(M, M, M); ok("MENU, MENU, MENU: start page over the live picture", page() == null && !v().dark && v().photo == null && menu().startsWith("Choose looks\nDevelop a R") && c.photo == null && v().row == 1 && !a.done && com.sony.scalar.hardware.CameraEx.held == 1); ok("  and the live picture is back", android.hardware.Camera.log.endsWith("off on "));
        key(OK); key(D, OK); ok("page again: the look is remembered", Looks.NAMES[v().at].equals(kept) && v().tick == -1); key(OK); a.dispatchKeyEvent(new KeyEvent(0, 516, 0)); a.onPause(); ok("switched off with the menus hidden: they come back", !v().bare); a.onDestroy(); Thread.sleep(100); ok("app closed with a picture on: let go", OptimizedImage.live == 0);
        for (int k = 0; k < 3; k++) { Media.M.put(8L, 1); android.database.Cursor.rows = new Object[][] { row("avindex://n", 8, 1, 0, "x") }; Raws.mark(a.getContentResolver(), "card0", 10000008, 90 + 90 * k, new StringBuilder()); ok("turn " + (90 + 90 * k) + ": the right mark", Media.M.get(8L) == (k == 0 ? 6 : k == 1 ? 3 : 8)); }
        String rep = new String(java.nio.file.Files.readAllBytes(java.nio.file.Paths.get("card/A7BOXES/RAW.TXT"))); ok("report on the card", rep.contains("== 100-00006 RAW, Gold 200") && rep.contains("6000 x 4000") && rep.contains("Saved: 100-00006 with Gold 200"));
        open(); ok("no RAW photos: said", out().contains("no RAW photos")); key(OK, R, D, OK, D, OK, U); ok("  and the keys do nothing", page() != null && v().list == null); key(M); ok("  MENU leaves", page() == null);
        a.onPause(); a.onDestroy(); for (File x : new File("card/DCIM/100MSDCF").listFiles()) x.delete(); Object[][] many = new Object[1400][]; for (int i = 0; i < many.length; i++) many[i] = row("avindex://b", 1 + i, 0, 1, "2026"); Media.slow = 150; open(many); reads = Media.reads; key(OK); long t0 = System.currentTimeMillis(); for (int i = 0; i < 300; i++) { a.dispatchKeyEvent(new KeyEvent(0, D, i)); screen(null); } long t1 = System.currentTimeMillis() - t0; ok("1400 photos, slow card, key held down: " + t1 + " ms for 300 steps", v().at == 300 && t1 < 4000); ok("  the skipped ones are not read", Media.reads - reads < 40); ok("  no thumbnails in the files: made from the small pictures", tiny(5).split(" ").length == 5 && c.tiny.equals(m5(1400 - 298))); Media.slow = 0; screen("many");
        key(OK); ok("  taken", menu().contains("Photo 301 of 1400")); Thumbs h = (Thumbs) f(page(), "thumbs"); for (int i = 0; i < 40; i++) { v().list = null; h.see(20 * i, 5); Thread.sleep(30); } Thread.sleep(200); int kept2 = ((Map) f2(h, "have")).size(); ok("  only so many are kept: " + kept2, kept2 <= 90 && kept2 > 60); key(M); h.join(1000); ok("  page closed: the loader ends", page() == null && !h.isAlive());
        new File("card/DCIM/100MSDCF/bad").mkdirs(); FileOutputStream bad = new FileOutputStream("card/DCIM/100MSDCF/DSC00001.ARW"); bad.write(new byte[] { 'I', 'I', 42, 0, -1, -1, -1, 127 }); bad.close(); ok("a damaged RAW file: no thumbnail", Thumbs.read(new File("card/DCIM/100MSDCF/DSC00001.ARW")) == null);
               System.out.println("RAW PAGE PASS"); System.exit(0);
    }
}
E
mkdir -p src card; cp "$S"/src/com/a7boxes/*.java src/
# the shell, the tool file and the library are the camera's: put the pretend ones in
sed -i 's/static native void nativeExec(String command) throws IOException;/static void nativeExec(String command) { T.shell(command); }/' src/BoxesActivity.java
sed -i 's/System.loadLibrary("a7bridge");//' src/BoxesActivity.java src/RawPage.java
sed -i 's/        start("status");/        inside = new int[BOXES]; paint();/' src/BoxesActivity.java
grep -q 'T.shell' src/BoxesActivity.java
javac -nowarn -Xlint:none -encoding UTF-8 -d o $(find android com -name '*.java') src/*.java
# the page in each language beside the long test, each in its own folder
P=; for l in 0 1 2; do mkdir -p l$l/files l$l/card; (cd l$l; exec timeout 50 java -Dlang=$l -cp ../o com.a7boxes.T "$@" > out 2>&1) & P="$P $!"; done
r=0; timeout 50 java -cp o com.a7boxes.T "$@" || r=1; for p in $P; do wait $p || r=1; done; cat l?/out
if cmp l0/did l1/did && cmp l0/did l2/did && grep -q "photo 100-00008" l0/did; then echo "PASS keys do the same in every language, and the report is the same"; else echo "FAIL keys do the same in every language"; diff l0/did l1/did; diff l0/did l2/did; r=1; fi
exit $r
