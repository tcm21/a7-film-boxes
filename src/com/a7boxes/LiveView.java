package com.a7boxes;

import android.hardware.Camera;
import android.os.Handler;
import android.os.SystemClock;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.ViewGroup;
import android.widget.FrameLayout;

/**
 * The live picture behind the menus. No setting of the camera is changed here but the style, for the preview. Only one part of the app may hold the camera:
 * close() before the tool runs, before a RAW is developed and before LiveStyle.
 * On the ILCE-7 a screen (SurfaceView) that has shown one opening of the camera is refused by the next one, "startPreview failed", however
 * long you wait (1.16-a, Dec 28). So every opening gets a new one.
 */
final class LiveView implements SurfaceHolder.Callback {
    interface Said { void live(String problem); }              /* null: the picture is there */
    private static final int TRIES = 24, PAUSE = 250, AGAIN = 8;
    private final FrameLayout place;
    private final Said said;
    private final Handler later = new Handler();
    private SurfaceView screen;
    private SurfaceHolder holder;
    private Object ex;
    private Camera camera;
    private boolean surface, on, used;             /* the screen is there; it has been given to a camera */
    private int tries;
    private long since;
    private final StringBuilder story = new StringBuilder();

    LiveView(FrameLayout f, Said s) { place = f; said = s; renew(); }

    /** for the report: each opening, and what came of it */
    String story() { return story.length() == 0 ? " never opened" : story.toString(); }
    private void note(String s) { if (story.length() < 4000) story.append(s); }
    private String at() { return " at " + (SystemClock.elapsedRealtime() - since) + " ms"; }

    /** a new screen, at the very back. surfaceCreated follows when it is ready */
    @SuppressWarnings("deprecation")
    private void renew() {
        if (screen != null) { holder.removeCallback(this); place.removeView(screen); }
        surface = used = false;
        screen = new SurfaceView(place.getContext()); holder = screen.getHolder(); holder.addCallback(this);
        holder.setType(SurfaceHolder.SURFACE_TYPE_PUSH_BUFFERS);       /* Android 2.3 needs this for a camera picture */
        int all = ViewGroup.LayoutParams.FILL_PARENT;
        place.addView(screen, 0, new FrameLayout.LayoutParams(all, all));
    }

    boolean isOpen() { return ex != null; }

    /** the picture is there */
    boolean on() { return on; }

    /** the running style, for the preview: "ok ..." or why not */
    String style(String[] want) {
        String r; try { r = camera == null ? "no camera" : LiveStyle.put(camera, want); } catch (Throwable t) { r = why(t); }
        note(" style " + r + ","); return r;
    }

    void open() {
        if (ex != null) return;
        tries = 0; since = SystemClock.elapsedRealtime(); note("\n   opened:");
        take();
    }

    private void take() {
        try {
            Class<?> cx = Class.forName("com.sony.scalar.hardware.CameraEx");
            ex = cx.getMethod("open", int.class, Class.forName("com.sony.scalar.hardware.CameraEx$OpenOptions")).invoke(null, 0, null);
            camera = (Camera) cx.getMethod("getNormalCamera").invoke(ex);
        } catch (Throwable t) { String why = why(t); letGo(); note(" camera not opened: " + why); said.live(why); return; }
        if (used) renew(); else if (surface) start.run();
    }

    void close() { if (ex != null) { letGo(); note(", closed" + at()); } }

    private void letGo() {
        later.removeCallbacks(start);
        try { if (camera != null) camera.stopPreview(); } catch (Throwable t) {}
        try { if (ex != null) ex.getClass().getMethod("release").invoke(ex); } catch (Throwable t) { note(" not let go: " + why(t)); }
        ex = null; camera = null; on = false;
    }

    /** half-press */
    void focus(boolean on) { try { if (camera != null) { if (on) camera.autoFocus(null); else camera.cancelAutoFocus(); } } catch (Throwable t) {} }

    /* a camera just opened may refuse at first (seen on the A6000 by Recipe Lab), so ask again for 6 seconds; every 2 seconds with
     * the camera opened anew, on a new screen */
    private final Runnable start = new Runnable() {
        public void run() {
            if (camera == null || !surface) return;
            used = true;
            try { camera.setPreviewDisplay(holder); camera.startPreview(); }
            catch (Throwable t) {
                if (tries++ == 0) note(" refused (" + why(t) + ")" + at() + ",");
                if (tries >= TRIES) { note(" given up after " + tries + at()); said.live(why(t)); }
                else if (tries % AGAIN == 0) { note(" new camera" + at() + ","); letGo(); take(); }
                else later.postDelayed(this, PAUSE);
                return;
            }
            note(" on" + at() + ", refused " + tries); on = true; said.live(null);
        }
    };

    private static String why(Throwable t) { return String.valueOf(t.getCause() != null ? t.getCause() : t); }

    public void surfaceCreated(SurfaceHolder h) { if (h != holder) return; surface = true; later.removeCallbacks(start); start.run(); }
    public void surfaceChanged(SurfaceHolder h, int f, int w, int hh) {}
    public void surfaceDestroyed(SurfaceHolder h) { if (h != holder) return; surface = on = false; try { if (camera != null) camera.stopPreview(); } catch (Throwable t) {} }
}
