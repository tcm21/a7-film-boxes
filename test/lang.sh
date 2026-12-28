#!/bin/bash
# The texts in all languages (Lang, Say, TextEn): keys, places for values, and that what the tool and the settings say is recognised. Run on Linux or in WSL.
set -e
S=$(cd "$(dirname "$0")/.."; pwd); D=$(mktemp -d); trap 'rm -rf "$D"' EXIT; cd "$D"; mkdir -p src
cp "$S"/src/com/a7boxes/{Lang,Say,Looks,Text*}.java src/
cat > src/LangTest.java <<'E'
package com.a7boxes;
import java.nio.file.*; import java.util.*; import java.util.regex.*;
public class LangTest {
    static void ok(String n, Object bad) { boolean c = bad == null || bad.toString().equals("[]") || bad.equals(true); System.out.println((c ? "PASS " : "FAIL ") + n + (c ? "" : ": " + bad)); if (!c) System.exit(1); }
    static String read(Path p) throws Exception { return new String(Files.readAllBytes(p), "UTF-8"); }
    static boolean known(String s) { for (String[] t : TextEn.T) if (t[0].startsWith("r_") && Lang.match(t[1], s) != null) return true; return false; }
    public static void main(String[] a) throws Exception {
        Path src = Paths.get(a[0], "src/com/a7boxes"); String code = ""; try (DirectoryStream<Path> d = Files.newDirectoryStream(src, "*.java")) { for (Path p : d) if (!p.getFileName().toString().startsWith("Text")) code += read(p); }
        Map<String, String> en = new LinkedHashMap<String, String>(); List<String> bad = new ArrayList<String>(); for (String[] t : TextEn.T) if (en.put(t[0], t[1]) != null) bad.add(t[0]); ok("no key twice", bad);
        Matcher m = Pattern.compile("(?:Lang\\.t|more|say\\.add|new Say)\\(((?:[^(),;]|\\([^()]*\\))*)").matcher(code); int n = 0;
        while (m.find()) { Matcher k = Pattern.compile("\"([a-z][a-z_0-9]+)\"").matcher(m.group(1)); while (k.find()) { n++; if (!en.containsKey(k.group(1))) bad.add(k.group(1)); } }
        m = Pattern.compile("many\\(\"([a-z_]+)\"").matcher(code); while (m.find()) { n++; if (!en.containsKey(m.group(1) + "_1") || !en.containsKey(m.group(1) + "_n")) bad.add(m.group(1)); } ok("every key in the code has a text (" + n + " uses)", n > 80 ? bad : "too few");
        for (String k : en.keySet()) if (!k.startsWith("r_") && !code.contains("\"" + k + "\"") && !code.contains("\"" + k.replaceAll("_[1n]$", "") + "\"")) bad.add(k); ok("no text is left over", bad);
        /* what the tool can say, as it stands in its source; those that go on with a number or a name end without a line break */
        String c = read(Paths.get(a[0], "native/a7boxes.c")); m = Pattern.compile("\"= ((?:FAIL|Note:|A Recipe Lab|Toning: gone|Looks: UNEXPECTED)[^\"]*)\"").matcher(c); n = 0;
        while (m.find()) { n++; String s = m.group(1).replaceFirst("^FAIL *", ""); boolean whole = s.endsWith("\\n"); s = whole ? s.substring(0, s.length() - 2) : s; boolean k = whole && known(s); for (String t : en.values()) k |= !whole && t.startsWith(s + "{0}"); if (!k) bad.add(s); } ok("the tool's messages are all known (" + n + ")", n > 35 ? bad : "too few: " + n);
        String gt = read(Paths.get(a[0], "grain/native/a7grain.c")); m = Pattern.compile("\"= FAIL  ([^\"]*)\"").matcher(gt); n = 0; while (m.find()) { n++; String s = m.group(1); boolean whole = s.endsWith("\\n"); s = whole ? s.substring(0, s.length() - 2) : s; boolean k = whole && known(s); for (String t : en.values()) k |= !whole && t.startsWith(s + "{0}"); if (!k) bad.add(s); } if (!known("the grain tool did not finish") || !known("the pointer is not Sony's: 00000000; nothing written") || !known("could not write code; everything put back")) bad.add("grain"); ok("the grain tool's too (" + n + ")", n > 12 ? bad : "too few: " + n);
        for (String s : new String[] { "could not write name code; everything put back", "could not write look; NOT fully put back: pull the battery", "cannot open memory, error 13" }) if (!known(s)) bad.add(s);
        String b = read(src.resolve("BoxSettings.java")); m = Pattern.compile("(Note: the [^\"]*)\\\\n\"").matcher(b); n = 0; while (m.find()) { n++; if (!known(m.group(1))) bad.add(m.group(1)); } if (n != 2) bad.add("notes " + n);
        m = Pattern.compile("new (?:IOException|IllegalStateException)\\(\"([^\"]*)\"\\)").matcher(code); n = 0; while (m.find()) { n++; if (!known(m.group(1)) && !m.group(1).equals("the camera gave no preview")) bad.add(m.group(1)); } ok("the settings' notes and the app's own errors too (" + n + ")", n > 9 ? bad : "too few");
        ok("values are found, also one that comes twice", Arrays.toString(Lang.match(en.get("r_box_in_use"), "Note: box 6 is in use and the camera may still show its old style. Pick another box, then box 6 again.")).startsWith("[6, null") && Lang.match(en.get("r_box_in_use"), "Note: box 6 is in use and the camera may still show its old style. Pick another box, then box 5 again.") == null && Lang.match(en.get("r_checks"), "Checks did not pass; nothing written") != null && Lang.match(en.get("r_checks"), "checks did not pass") == null && Lang.match(en.get("r_open_memory"), "cannot open memory, error 13")[0].equals("13"));
        for (int l = 1; l < 3; l++) { String[][] t = l == 1 ? TextJa.T : TextVi.T; Map<String, String> had = new HashMap<String, String>();
            for (String[] x : t) { String e = en.get(x[0]); if (e == null || had.put(x[0], x[1]) != null) { bad.add("key " + x[0]); continue; } for (int k = 0; k < 4; k++) if (e.contains("{" + k + "}") != x[1].contains("{" + k + "}")) bad.add("places in " + x[0]); if (!java.text.Normalizer.isNormalized(x[1], java.text.Normalizer.Form.NFC)) bad.add("letters in " + x[0]); }
            for (String k : en.keySet()) if (!had.containsKey(k)) bad.add("missing " + k); ok((l == 1 ? "Japanese" : "Vietnamese") + ": every text, places and ready-made letters (" + t.length + ")", bad);
            n = 0; for (String k : had.keySet()) { String e = en.get(k), s = had.get(k); if (e.contains("attery")) { n++; if (!s.contains(l == 1 ? "バッテリーを抜" : "tháo pin")) bad.add(k); if (e.contains("for a minute") != s.contains(l == 1 ? "1分" : "một phút")) bad.add("how long: " + k); } if (e.contains("Do not switch off") && !s.contains(l == 1 ? "電源を切らないで" : "Đừng tắt máy")) bad.add(k); if (e.contains("Do not switch off")) n++; }
            ok("  battery out, and do not switch off: said wherever English says it (" + n + ")", n > 15 ? bad : "too few: " + n);
            Lang.on = l; if (!Lang.line("the player still takes the RAW first: take the battery out for a minute").equals(had.get("r_player")) || !Lang.line("Note: box 4 is not set to Standard").contains("4") || !Lang.line("something new").equals("something new")) bad.add(Lang.line("x")); ok("  the tool's lines come in the language, unknown ones as they are", bad); Lang.on = 0; }
        System.out.println("LANG PASS");
    }
}
E
javac -nowarn -encoding UTF-8 -d o src/*.java
timeout 30 java -cp o com.a7boxes.LangTest "$S"
