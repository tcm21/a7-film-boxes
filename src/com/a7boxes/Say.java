package com.a7boxes;

import java.util.ArrayList;

/** Something to say, kept apart from its words: in the language of the screen for the owner, and in English for the report. Each part is a line of its own. */
final class Say {
    private final ArrayList<Object[]> parts = new ArrayList<Object[]>();

    Say() {}
    Say(String key, Object... v) { add(key, v); }

    /** one more line */
    Say add(String key, Object... v) { parts.add(new Object[] { key, v }); return this; }

    /** a line that is English already: from the tool, or why something failed */
    static Say line(String s) { Say x = new Say(); x.parts.add(new Object[] { null, s }); return x; }

    static Say why(Throwable t) { return line(t.getMessage() == null ? t.toString() : t.getMessage()); }

    /** a look's name */
    static Say look(int n) { return n == 0 ? new Say("own") : line(Looks.NAMES[n]); }

    String in(int lang) {
        StringBuilder s = new StringBuilder();
        for (int i = 0; i < parts.size(); i++) {
            Object[] p = parts.get(i);
            s.append(i > 0 ? "\n" : "").append(p[0] == null ? Lang.line(lang, (String) p[1]) : Lang.in(lang, (String) p[0], (Object[]) p[1]));
        }
        return s.toString();
    }

    @Override public String toString() { return in(Lang.on); }
}
