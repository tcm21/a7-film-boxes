package com.a7boxes;

import java.util.ArrayList;
import java.util.TreeMap;

/**
 * The words on the screen, one table for each language (TextEn, TextJa, TextVi). The language is that of the camera's menu, or English if there is no table for it.
 * Every text is a whole sentence with places {0}, {1} for its values, as the
 * order of words differs. What a table lacks is shown in English. Reports on the card are always English (see Say).
 */
final class Lang {
    private Lang() {}
    static final int EN = 0, JA = 1, VI = 2;
    /** as Android calls them, and as the names of the menu's text files do */
    static final String[] ANDROID = { "en", "ja", "vi" }, MENU = { "english", "japanese", "vietnamese" };
    /** the language of the screen */
    static volatile int on = EN;
    private static final String[][][] TABLES = { TextEn.T, TextJa.T, TextVi.T };
    private static final ArrayList<TreeMap<String, String>> MAPS = new ArrayList<TreeMap<String, String>>();
    static {
        for (int i = 0; i < TABLES.length; i++) {
            TreeMap<String, String> m = new TreeMap<String, String>();
            for (int k = 0; k < TABLES[i].length; k++) m.put(TABLES[i][k][0], TABLES[i][k][1]);
            MAPS.add(m);
        }
    }

    private static int find(String[] names, String s) { for (int i = 0; i < names.length; i++) if (names[i].equals(s)) return i; return EN; }

    /**
     * The language to start with, before the tool has looked. android: what the camera tells its apps, as "ja_JP". kept: from the last time, that
     * and what the tool found, as "ja_JP=japanese". If the camera still tells its apps the same, the tool's answer still holds; if not, the menu was changed.
     */
    static int first(String android, String kept) {
        return kept.startsWith(android + "=") ? menu(kept.substring(android.length() + 1)) : find(ANDROID, android.substring(0, Math.max(0, android.indexOf('_'))));
    }

    /** the language for the menu's, by the name of its text file */
    static int menu(String name) { return find(MENU, name); }

    /** the menu's language in a report of the tool, or null */
    static String inReport(String t) {
        String is = "\n  menu language "; int i = t.indexOf(is), e = i += is.length(); if (i < is.length()) return null;
        while (e < t.length() && t.charAt(e) >= 'a' && t.charAt(e) <= 'z') e++;
        return e > i ? t.substring(i, e) : null;
    }

    /** the text for the screen */
    static String t(String key, Object... v) { return in(on, key, v); }

    static String in(int lang, String key, Object... v) {
        String s = MAPS.get(lang).get(key); if (s == null) s = MAPS.get(EN).get(key); if (s == null) return key;
        StringBuilder o = new StringBuilder();
        for (int i = 0; i < s.length(); i++) {
            int n = place(s, i); if (n < 0 || n >= v.length) { o.append(s.charAt(i)); continue; }
            o.append(v[n] instanceof Say ? ((Say) v[n]).in(lang) : String.valueOf(v[n])); i += 2;
        }
        return o.toString();
    }

    /** the number of the place that starts at i, or -1 */
    private static int place(String s, int i) { return i + 2 < s.length() && s.charAt(i) == '{' && s.charAt(i + 2) == '}' && Character.isDigit(s.charAt(i + 1)) ? s.charAt(i + 1) - '0' : -1; }

    /** all looks, for a list. In English this is Looks.NAMES itself */
    static String[] looks() {
        if (on == EN) return Looks.NAMES;
        String[] l = new String[Looks.NAMES.length]; for (int i = 0; i < l.length; i++) l[i] = look(i); return l;
    }

    /** a look's name: the films keep theirs in every language */
    static String look(int n) { return n == 0 ? t("own") : Looks.NAMES[n]; }

    /**
     * A line of the tool, of the boxes' settings or of an error, for the screen. Those are written in English, as they also go into the reports;
     * the texts whose key starts with "r_" are what they can say. One that is not known stays English.
     */
    static String line(String s) { return line(on, s); }

    static String line(int lang, String s) {
        if (lang == EN || s == null) return s;
        for (int k = 0; k < TextEn.T.length; k++) if (TextEn.T[k][0].startsWith("r_")) {
            String[] v = match(TextEn.T[k][1], s); if (v != null) return in(lang, TextEn.T[k][0], (Object[]) v);
        }
        return s;
    }

    /** the values that make this text say s, or null if it cannot. The first letter may be a capital in one of them only */
    static String[] match(String text, String s) {
        String[] v = new String[10]; int at = 0, i = 0;
        while (i < text.length()) {
            int n = place(text, i);
            if (n < 0) {
                if (at >= s.length()) return null;
                char a = text.charAt(i), b = s.charAt(at); if (a != b && (i > 0 || Character.toUpperCase(a) != Character.toUpperCase(b))) return null;
                i++; at++; continue;
            }
            i += 3; int to = i; while (to < text.length() && place(text, to) < 0) to++;
            int end = to == i ? s.length() : to == text.length() ? s.length() - (to - i) : s.indexOf(text.substring(i, to), at);
            if (end < at) return null;
            String w = s.substring(at, end); if (v[n] != null && !v[n].equals(w)) return null;
            v[n] = w; at = end;
        }
        return at == s.length() ? v : null;
    }
}
