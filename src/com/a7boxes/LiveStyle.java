package com.a7boxes;

import android.hardware.Camera;
import java.lang.reflect.Method;

/**
 * The style the camera is running with, set through Sony's camera class as Recipe Lab does (its openCamera and applyPreview).
 * The Creative Style page shows this, not the box's own settings, for the box in use when it opens.
 */
final class LiveStyle {
    private LiveStyle() {}
    private static final String[] KEYS = { "color-mode", "contrast", "saturation", "sharpness" };
    private static String line(Camera.Parameters p) { StringBuilder s = new StringBuilder(); for (int i = 0; i < 4; i++) s.append(i > 0 ? "/" : "").append(p.get(KEYS[i])); return s.toString(); }

    /** on a camera that is open already */
    static String put(Camera c, String[] want) {
        Camera.Parameters p = c.getParameters(); String before = line(p);
        for (int i = 0; i < 4; i++) p.set(KEYS[i], want[i]);
        c.setParameters(p);
        p = c.getParameters();
        for (int i = 0; i < 4; i++) if (!want[i].equals(p.get(KEYS[i]))) return "the camera kept " + line(p);
        return "ok " + before + " > " + line(p);
    }

    /** want: values for KEYS, or null to only look. was: the style the settings say is on. Returns "ok ..." or the reason it was not done. */
    static String set(String was, String[] want) {
        Object ex = null;
        try {
            Class<?> cx = Class.forName("com.sony.scalar.hardware.CameraEx");
            Method open = cx.getMethod("open", int.class, Class.forName("com.sony.scalar.hardware.CameraEx$OpenOptions"));
            ex = open.invoke(null, 0, null);
            Camera c = (Camera) cx.getMethod("getNormalCamera").invoke(ex);
            Camera.Parameters p = c.getParameters();
            String before = line(p);
            if (want == null) return "ok " + before;
            /* dial 1 or 2 runs a stored set of its own: leave that alone */
            if (!was.equals(p.get(KEYS[0])) && !want[0].equals(p.get(KEYS[0]))) return "the camera runs " + before + ", the settings say " + was;
            return put(c, want);
        } catch (Throwable t) {
            return String.valueOf(t.getCause() != null ? t.getCause() : t);
        } finally {
            try { if (ex != null) ex.getClass().getMethod("release").invoke(ex); } catch (Throwable t) {}
        }
    }
}
