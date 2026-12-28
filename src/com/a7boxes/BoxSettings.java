package com.a7boxes;

/**
 * Sets the Style Boxes that get a look to Standard, contrast 0, saturation 0 and the look's sharpness: the settings the menu itself
 * stores for a box. Everything is read and checked before the first write, and each write is read back.
 */
final class BoxSettings {
    private BoxSettings() {}
    static native int nativeSetting(int op, int id, int value);

    /** the camera's settings; the test puts its own in place */
    static class Store {
        int attr(int id) { return nativeSetting(0, id, 0); }
        int read(int id) { return nativeSetting(1, id, 0); }
        int write(int id, int value) { return nativeSetting(2, id, value); }
        void sync() { nativeSetting(3, 0, 0); }
        String live(String was, String[] want) { return LiveStyle.set(was, want); }
    }
    static Store store = new Store();

    /** the setting before box 1's: style, contrast, saturation, sharpness */
    private static final int[] ID = { 0x0107075b, 0x01070a0e, 0x01070a14, 0x01070a1a };
    /** the style in use: its box less one (255 for none), and its style, contrast, saturation, sharpness (as in Recipe Lab) */
    private static final int IN_USE = 0x01070762;
    private static final int[] LIVE = { 0x01070175, 0x01070178, 0x01070187, 0x0107018a };
    private static final String[] MODE = { "?", "standard", "vivid", "neutral", "portrait", "landscape", "mono", "clear", "deep", "light", "sunset", "night", "red-leaves", "?", "sepia" };
    static final int BOXES = 6, STANDARD = 1;
    private static final String[] STYLE = { "?", "Standard", "Vivid", "Neutral", "Portrait", "Landscape", "B&W", "Clear", "Deep", "Light", "Sunset", "Night Scene", "Autumn Leaves", "?", "Sepia" };

    private static int signed(int b) { return b > 127 ? b - 256 : b; }
    private static String line(int[] v) { return STYLE[v[0]] + " " + signed(v[1]) + "/" + signed(v[2]) + "/" + signed(v[3]); }

    /** the style in use as the camera class wants it, or null if it is Standard 0/0 or cannot be read */
    static String[] base() {
        String[] s = new String[4];
        for (int k = 0; k < 4; k++) {
            int x = store.read(LIVE[k]); if (x < 0 || (k == 0 ? x >= MODE.length || "?".equals(MODE[x]) : Math.abs(signed(x)) > 3)) return null;
            s[k] = k == 0 ? MODE[x] : String.valueOf(signed(x));
        }
        return s[0].equals(MODE[STANDARD]) && s[1].equals("0") && s[2].equals("0") ? null : s;
    }

    /** all boxes, or null with the reason in say if any value is not what these settings can hold */
    private static int[][] read(StringBuilder say) {
        int[][] v = new int[BOXES + 1][4];
        for (int b = 1; b <= BOXES; b++) for (int k = 0; k < 4; k++) {
            int x = v[b][k] = store.read(ID[k] + b);
            boolean good = x >= 0 && (k == 0 ? x < STYLE.length && !"?".equals(STYLE[x]) : Math.abs(signed(x)) <= 3);
            if (!good) { say.append("  box ").append(b).append(" setting ").append(Integer.toHexString(ID[k] + b)).append(" reads ").append(x).append('\n'); return null; }
        }
        return v;
    }

    /** for the report, and a note for a box whose look will be wrong */
    static String show(int[] look) {
        StringBuilder s = new StringBuilder();
        int[][] v = read(s);
        if (v == null) return s + "  box settings could not be read\n";
        for (int b = 1; b <= BOXES; b++) s.append("  box ").append(b).append(" is set to ").append(line(v[b])).append('\n');
        s.append("  in use: box setting ").append(store.read(IN_USE)).append(", style");
        for (int k = 0; k < 4; k++) s.append(' ').append(signed(store.read(LIVE[k])));
        s.append('\n');
        for (int b = 1; b <= BOXES; b++) if (look[b - 1] > 0 && v[b][0] != STANDARD) s.append("= Note: box ").append(b).append(" is not set to Standard\n");
        return s.toString();
    }

    /** look: the number for each box, 0 for none. Every box with a look is reset, whatever was in it. */
    static String set(int[] look) {
        StringBuilder s = new StringBuilder();
        int[][] v = read(s);
        if (v == null) return s + "= Note: the boxes' settings are not as expected, so none was changed. Set the boxes to Standard yourself.\n";
        boolean any = false;
        for (int b = 1; b <= BOXES; b++) for (int k = 0; k < 4 && look[b - 1] > 0; k++) {
            int a = store.attr(ID[k] + b);
            if (a < 0 || (a & 1) != 0) return s.append("  box ").append(b).append(" setting ").append(Integer.toHexString(ID[k] + b)).append(" attribute ").append(a)
                .append("\n= Note: the camera protects the boxes' settings, so none was changed. Set the boxes to Standard yourself.\n").toString();
        }
        for (int b = 1; b <= BOXES; b++) {
            int n = look[b - 1];
            if (n <= 0) continue;
            int[] want = { STANDARD, 0, 0, Looks.SHARP[n] & 0xff };
            boolean ok = true, changed = false;
            for (int k = 0; k < 4 && ok; k++) {
                if (v[b][k] == want[k]) continue;
                int r = store.write(ID[k] + b, want[k]); any = changed = true;
                ok = r == 0 && store.read(ID[k] + b) == want[k];
                if (!ok) s.append("  box ").append(b).append(" setting ").append(Integer.toHexString(ID[k] + b)).append(": write gave ").append(r).append('\n');
            }
            if (!ok) s.append("= Note: box ").append(b).append(" could not be set. Set it to Standard, sharpness ").append(Looks.SHARP[n]).append(" yourself.\n");
            else if (changed) s.append("= Box ").append(b).append(" set to ").append(line(want)).append(" (was ").append(line(v[b])).append(")\n");
        }
        String note = live(look, s);
        if (any || note != null) store.sync();
        if (note != null && note.length() > 0) s.append("= Note: ").append(note).append('\n');
        return s.toString();
    }

    /**
     * If a box with a look is in use, the camera still runs that box's old style, and the menu shows it. So set that too: the
     * settings first, then the running camera. Null: nothing to do. Empty: done. Otherwise what to tell the owner.
     */
    private static String live(int[] look, StringBuilder s) {
        int b = store.read(IN_USE) + 1;
        if (b < 1 || b > BOXES || look[b - 1] <= 0) return null;
        String todo = "box " + b + " is in use and the camera may still show its old style. Pick another box, then box " + b + " again.";
        int sharp = Looks.SHARP[look[b - 1]];
        int[] want = { STANDARD, 0, 0, sharp & 0xff }, old = new int[4];
        for (int k = 0; k < 4; k++) {
            old[k] = store.read(LIVE[k]); int a = store.attr(LIVE[k]);
            boolean good = old[k] >= 0 && (k == 0 ? old[k] < MODE.length && !"?".equals(MODE[old[k]]) : Math.abs(signed(old[k])) <= 3);
            if (!good || a < 0 || (a & 1) != 0) { s.append("  in use: setting ").append(Integer.toHexString(LIVE[k])).append(" reads ").append(old[k]).append(", attribute ").append(a).append('\n'); return todo; }
        }
        for (int k = 0; k < 4; k++) {
            if (old[k] == want[k]) continue;
            int r = store.write(LIVE[k], want[k]);
            if (r != 0 || store.read(LIVE[k]) != want[k]) { s.append("  in use: setting ").append(Integer.toHexString(LIVE[k])).append(": write gave ").append(r).append('\n'); return todo; }
        }
        String c = store.live(MODE[old[0]], new String[] { MODE[STANDARD], "0", "0", String.valueOf(sharp) });
        s.append("  in use: box ").append(b).append(", was ").append(line(old)).append("; camera: ").append(c).append('\n');
        return c.startsWith("ok") ? "" : todo;
    }
}
