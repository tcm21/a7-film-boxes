package com.a7boxes;

import android.content.res.AssetFileDescriptor;
import java.io.File;
import java.io.IOException;

/**
 * Film grain for new photos: runs the tool a7grain, and keeps what its last report said. The tool puts code into the camera's memory that adds each
 * look's grain when a photo is saved. That code reads the grain from this app's own package, so it has to be told again where that is after
 * every update of the app: "Install" does so.
 */
final class Grain {
    /** each look's grain, as Looks.NAMES: 0 none, 2 light, 4 medium, 8 strong. The build compares it with grain/native/lookgrain.h */
    static final int[] LEVEL = { 0, 2, 2, 2, 4, 2, 2, 2, 0, 4, 8, 2, 2, 8, 8, 0, 8, 4, 0, 2, 4, 4, 8, 4, 2, 4 };
    /** with the looks, or none: the owner's choice */
    boolean wanted = true;
    /** the last report: read at all; grain is on; the camera still has an older place of the grain file, or another version's code; the last
     *  installing or switching failed */
    boolean known, on, old, failed;

    /** the text (Lang) for a look's grain */
    static String name(int look) { int l = LEVEL[look]; return l == 0 ? "no_grain" : l < 4 ? "light_grain" : l < 8 ? "medium_grain" : "strong_grain"; }

    /** Runs a7grain; cmd: status, looks, plain or remove. Not on the screen's thread. A failure of any kind is in the report, as a line "= FAIL" */
    static String run(BoxesActivity a, String cmd) {
        try {
            File exe = a.prepare("a7grain"); AssetFileDescriptor f = a.getAssets().openFd("grain.bin"); long at = f.getStartOffset(); f.close();
            return BoxesActivity.exec(a.getFilesDir(), exe, cmd + " /proc '/android" + a.getPackageCodePath() + "' " + at);
        } catch (Throwable t) { return "= FAIL  " + (t.getClass() == IOException.class ? t.getMessage() : t.toString()) + "\n"; }
    }

    static boolean ok(String report) { return BoxesActivity.ended(report) && report.contains(BoxesActivity.END + "0"); }

    void read(String report) {
        failed = false;
        known = report.contains("\n= Hook: "); on = report.contains("\n= Grain: WITH THE LOOKS"); old = on && report.contains("\n= Note: the grain file has moved") || report.contains("\n= Hook: ANOTHER VERSION");
    }

    /** the camera does not have what the owner chose */
    boolean gap() { return failed || known && (on != wanted || old); }

    /** why it failed, or null */
    static Say problem(String report) {
        if (ok(report)) return null; String[] l = report.split("\n");
        for (int i = 0; i < l.length; i++) if (l[i].startsWith("= FAIL")) return Say.line(l[i].substring(6).trim());
        return Say.line("the grain tool did not finish");
    }

    /** the lines for the page Check, in English as all of the report */
    static String lines(String report) {
        StringBuilder s = new StringBuilder("Film grain\n"); String[] l = report.split("\n");
        for (int i = 0; i < l.length; i++) if (l[i].startsWith("= ")) s.append(l[i].substring(2)).append('\n');
        return s.toString();
    }
}
