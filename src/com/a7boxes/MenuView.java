package com.a7boxes;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.View;
import java.util.ArrayList;

/**
 * The see-through menus over the picture: a sidebar on the left, a list that opens to its right, a line of news at the bottom right,
 * a page of text, and a solid panel for what the owner has to act on. It only draws what the page puts into its fields. All sizes are
 * parts of the screen's height, as the screen is not known beforehand. Android 2.3.7: see-through is done with colours only.
 */
final class MenuView extends View {
    static final int SIDE = 0x99000000, LIST = 0x80000000, TEXT = 0xcc000000, SOLID = 0xff202020;
    private static final int SEL = 0xfffac775, INK = 0xff412402, WHITE = 0xffffffff, SOFT = 0xffdddddd;
    /** the sidebar: a title and a small line for each row, and the chosen row */
    String[] rows = {}, subs = {};
    int row;
    /** the list to its right, or null; at: the cursor, tick: the entry that is on, or -1 */
    String[] list;
    int at, tick = -1;
    /** the list is of photos: thumbnails on black, with a small line under each name. Else null */
    interface Pictures { Bitmap get(int i); void see(int from, int n); }
    Pictures pictures;
    String[] kinds;
    /** ordinary news, a page of text from its line "top" on, and a problem; each may be null */
    String news, text, alert;
    int top;
    /** a page over a photo instead of the live picture: black behind it, and the photo once there is one. bare: only the picture, no menus */
    boolean dark, bare;
    Bitmap photo;
    private boolean more;
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint fine = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final RectF r = new RectF();

    MenuView(Context c) { super(c); }

    /** the page of text goes on below the screen */
    boolean more() { return more; }

    private void type(float size, int colour, boolean bold) {
        p.setTextSize(size); p.setColor(colour); p.setFakeBoldText(bold);
    }

    private void box(Canvas c, float x, float y, float w, float h, int colour) {
        p.setColor(colour); r.set(x, y, x + w, y + h); c.drawRoundRect(r, h * .1f, h * .1f, p);
    }

    private String cut(String s, float w) {
        if (p.measureText(s) <= w) return s;
        int n = s.length(); while (n > 1 && p.measureText(s.substring(0, n) + "...") > w) n--;
        return s.substring(0, n) + "...";
    }

    /** Japanese has no spaces: a line may end after any of its letters, but not before the first of these nor after the second */
    private static final String NOT_FIRST = "。、，．・：；！？」』）】〉》ー…々ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ.,:;!?)", NOT_LAST = "「『（【〈《(";

    private static boolean japanese(char c) { return c >= 0x2e80 && c < 0xfb00 || c >= 0xff00 && c < 0xfff0; }

    /** how many letters at the start of s stay together: up to a space, or to where a Japanese line may end */
    private static int word(String s) {
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i); if (c == ' ') return i; if (i == 0) continue;
            char b = s.charAt(i - 1); if ((japanese(b) || japanese(c)) && NOT_FIRST.indexOf(c) < 0 && NOT_LAST.indexOf(b) < 0) return i;
        }
        return s.length();
    }

    private ArrayList<String> wrap(String s, float w) {
        ArrayList<String> o = new ArrayList<String>();
        String[] l = s.split("\n");
        for (int i = 0; i < l.length; i++) {
            String line = "", rest = l[i], gap = "";
            while (rest.length() > 0) {
                int k = word(rest); String word = rest.substring(0, k);
                if (line.length() > 0 && p.measureText(line + gap + word) > w) { o.add(line); line = ""; }
                line = line.length() > 0 ? line + gap + word : word;
                boolean space = k < rest.length() && rest.charAt(k) == ' '; gap = space ? " " : ""; rest = rest.substring(space ? k + 1 : k);
            }
            o.add(cut(line, w));
        }
        return o;
    }

    @Override protected void onDraw(Canvas c) {
        float w = getWidth(), h = getHeight(), pad = h * .014f, side = w * .33f;
        if (dark) {
            p.setColor(0xff000000); c.drawRect(0, 0, w, h, p);
            if (photo != null && (list == null || pictures == null)) { place(photo, w, h); c.drawBitmap(photo, null, r, fine); }
        }
        if (bare && alert == null && pictures == null) return;
        p.setColor(SIDE); c.drawRect(0, 0, side, h, p);
        float rh = Math.min(h * .134f, (h - 2 * pad) / Math.max(1, rows.length));
        for (int i = 0; i < rows.length; i++) {
            float y = pad + i * rh; boolean on = i == row, here = on && list == null && text == null, two = subs[i].length() > 0;
            if (here) box(c, pad, y, side - 2 * pad, rh - pad / 2, SEL);
            else if (on) box(c, pad, y, side - 2 * pad, rh - pad / 2, 0x55fac775);
            type(h * .046f, here ? INK : WHITE, on); c.drawText(cut(rows[i], side - 5 * pad), 2.5f * pad, y + rh * (two ? .43f : .6f), p);
            if (two) { type(h * .038f, here ? INK : SOFT, false); c.drawText(cut(subs[i], side - 5 * pad), 2.5f * pad, y + rh * .8f, p); }
        }
        if (list != null && pictures != null) { pictures(c, side, w - side, h, pad); if (alert != null) alert(c, w, h, pad); return; }
        if (list != null) list(c, side, h, w * .38f, pad);
        if (text != null) text(c, side, w - side, h, pad);
        else if (news != null) {
            float x = side + (list != null ? w * .38f : 0) + 2 * pad, max = w - x - 4 * pad; type(h * .042f, WHITE, false);
            ArrayList<String> l = wrap(news, max); float lh = h * .054f, top = h - pad - l.size() * lh - pad, wide = 0;
            for (int i = 0; i < l.size(); i++) wide = Math.max(wide, p.measureText(l.get(i)));
            p.setColor(SIDE); r.set(w - pad - wide - 2 * pad, top, w - pad, h - pad); c.drawRoundRect(r, pad / 2, pad / 2, p);
            type(h * .042f, WHITE, false); for (int i = 0; i < l.size(); i++) c.drawText(l.get(i), w - 2 * pad - wide, top + lh * (i + .85f), p);
        }
        if (alert != null) alert(c, w, h, pad);
    }

    /** the photo's place: whole, over the full width; an upright one beside the sidebar */
    private void place(Bitmap b, float w, float h) {
        float pw = b.getWidth(), ph = b.getHeight(), x = pw > ph ? 0 : w * .33f, z = Math.min((w - x) / pw, h / ph);
        int a = Math.round(pw * z), e = Math.round(ph * z), l = Math.round(x + (w - x - a) / 2), t = Math.round((h - e) / 2); r.set(l, t, l + a, t + e);
    }

    /** a copy in just the size it is drawn in. Made once, on another thread: scaling at every key press made the menus slow */
    Bitmap fit(Bitmap b) {
        float w = getWidth(), h = getHeight(); if (b == null || w < 1 || h < 1) return b;
        float x = b.getWidth() > b.getHeight() ? 0 : w * .33f, z = Math.min((w - x) / b.getWidth(), h / b.getHeight());
        return Bitmap.createScaledBitmap(b, Math.max(1, Math.round(b.getWidth() * z)), Math.max(1, Math.round(b.getHeight() * z)), true);
    }

    private void pictures(Canvas c, float x, float w, float h, float pad) {
        float rh = (h - 2 * pad) / 5, bw = (rh - pad) * 1.5f, bh = rh - pad; int n = Math.min(list.length, 5), from = Math.max(0, Math.min(at - 2, list.length - n));
        pictures.see(from, n);
        for (int i = from; i < from + n; i++) {
            float y = pad + (i - from) * rh; boolean on = i == at; Bitmap b = pictures.get(i);
            if (on) box(c, x + pad, y, w - 3.5f * pad, rh - pad / 3, SEL);
            float l = x + 1.6f * pad, t = y + pad / 3; p.setColor(0xff000000); c.drawRect(l, t, l + bw, t + bh, p);
            if (b == null) { p.setColor(0xff303030); c.drawRect(l + 1, t + 1, l + bw - 1, t + bh - 1, p); }
            else { float z = Math.min(bw / b.getWidth(), bh / b.getHeight()), a = b.getWidth() * z, e = b.getHeight() * z; r.set(l + (bw - a) / 2, t + (bh - e) / 2, l + (bw + a) / 2, t + (bh + e) / 2); c.drawBitmap(b, null, r, fine); }
            float s = l + bw + 2 * pad, room = x + w - 4 * pad - s;
            type(h * .046f, on ? INK : WHITE, on); c.drawText(cut(list[i], room), s, y + rh * .45f, p);
            type(h * .038f, on ? INK : SOFT, false); c.drawText(cut(kinds[i], room), s, y + rh * .72f, p);
        }
        bar(c, x + w, h, pad, from, n);
    }

    private void bar(Canvas c, float end, float h, float pad, int from, int n) {
        if (n >= list.length) return;
        float t = h - 2 * pad, x = end - 1.4f * pad, len = Math.max(4 * pad, t * n / list.length), y = pad + (t - len) * from / (list.length - n);
        p.setColor(0x40ffffff); c.drawRect(x, pad, x + .6f * pad, pad + t, p); p.setColor(SEL); c.drawRect(x, y, x + .6f * pad, y + len, p);
    }

    private void list(Canvas c, float x, float h, float w, float pad) {
        p.setColor(LIST); c.drawRect(x, 0, x + w, h, p);
        float rh = h * .08f; int n = Math.min(list.length, (int) ((h - 2 * pad) / rh)), from = Math.max(0, Math.min(at - n / 2, list.length - n));
        for (int i = from; i < from + n; i++) {
            float y = pad + (i - from) * rh; boolean on = i == at;
            if (on) box(c, x + pad, y, w - 3.5f * pad, rh - pad / 2, SEL);
            if (i == tick) {                                    /* drawn, as the camera's letters may not have a tick */
                p.setColor(on ? INK : SEL); p.setStrokeWidth(h * .008f);
                c.drawLine(x + 2 * pad, y + rh * .5f, x + 3 * pad, y + rh * .66f, p); c.drawLine(x + 3 * pad, y + rh * .66f, x + 4.6f * pad, y + rh * .26f, p);
            }
            type(h * .043f, on ? INK : WHITE, on || i == tick); c.drawText(cut(list[i], w - 8.6f * pad), x + 5.2f * pad, y + rh * .62f, p);
        }
        bar(c, x + w, h, pad, from, n);
    }

    private void text(Canvas c, float x, float w, float h, float pad) {
        p.setColor(TEXT); c.drawRect(x, 0, x + w, h, p); type(h * .038f, WHITE, false);
        ArrayList<String> l = wrap(text, w - 4 * pad); float lh = h * .05f; int n = (int) ((h - 2 * pad) / lh);
        top = Math.max(0, Math.min(top, l.size() - n)); more = top + n < l.size();
        for (int i = top; i < Math.min(l.size(), top + n); i++) c.drawText(l.get(i), x + 2 * pad, pad + lh * (i - top + .8f), p);
    }

    private void alert(Canvas c, float w, float h, float pad) {
        float x = w * .1f, in = w * .8f - 6 * pad, lh = h * .058f; type(h * .044f, WHITE, false);
        ArrayList<String> l = wrap(alert, in); float bh = lh * (l.size() + 1.6f) + 4 * pad, y = Math.max(0, (h - bh) / 2);
        p.setColor(SEL); r.set(x - 2, y - 2, w - x + 2, y + bh + 2); c.drawRoundRect(r, pad, pad, p); p.setColor(SOLID); r.set(x, y, w - x, y + bh); c.drawRoundRect(r, pad, pad, p);
        type(h * .044f, WHITE, false); for (int i = 0; i < l.size(); i++) c.drawText(l.get(i), x + 3 * pad, y + 2 * pad + lh * (i + .8f), p);
        type(h * .044f, SEL, true); c.drawText(Lang.t("ok"), x + 3 * pad, y + bh - 2 * pad, p);
    }
}
