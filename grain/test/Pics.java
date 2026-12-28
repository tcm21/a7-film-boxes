import java.awt.image.BufferedImage;
import java.io.*;
import java.util.*;
import javax.imageio.*;
import javax.imageio.metadata.*;
import javax.imageio.plugins.jpeg.*;
import javax.imageio.stream.*;
import org.w3c.dom.*;

/** Four made-up photos of the camera's kind for the grain tests: baseline, 4:2:2. Two have the texture's own quantiser steps, as the camera's JPEG Fine
 *  photos do, two have others. Pics texture.bin <out folder> */
public class Pics {
    static final int[] Z = { 0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63 };
    static JPEGQTable table(byte[] q, int k) { int[] t = new int[64]; for (int i = 0; i < 64; i++) t[Z[i]] = Math.min(255, Math.max(1, (q[i] & 255) * k / 4)); return new JPEGQTable(t); }
    static void all(Node n, String name, List<IIOMetadataNode> o) { if (n.getNodeName().equals(name)) o.add((IIOMetadataNode) n); for (Node c = n.getFirstChild(); c != null; c = c.getNextSibling()) all(c, name, o); }
    public static void main(String[] a) throws Exception {
        byte[] q = new byte[64]; DataInputStream in = new DataInputStream(new FileInputStream(a[0])); in.readFully(q); in.close();
        int[][] size = { { 3008, 2000 }, { 2000, 3008 }, { 3000, 1992 }, { 2992, 2008 } }; int[] step = { 4, 4, 2, 9 };
        for (int k = 0; k < 4; k++) {
            int w = size[k][0], h = size[k][1]; BufferedImage m = new BufferedImage(w, h, BufferedImage.TYPE_INT_RGB); Random r = new Random(k + 1);
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {       /* smooth light, a fine pattern, hard edges, noise; darkest and brightest too */
                double v = 128 + 127 * Math.sin(x / 400.0 + k) * Math.cos(y / 300.0) + ((x / 160 + y / 160) % 5 == 0 ? 30 * Math.sin(x * .7) * Math.sin(y * .5) : 0) + ((x / 97 + y / 61) % 11 == 0 ? 60 : 0) + r.nextGaussian() * 5;
                int c = (int) Math.max(0, Math.min(255, v)), d = (int) Math.max(0, Math.min(255, v + 40 * Math.sin(y / 200.0))); m.setRGB(x, y, c << 16 | d << 8 | (c + d) / 2);
            }
            ImageWriter i = ImageIO.getImageWritersByFormatName("jpeg").next(); ImageWriteParam p = i.getDefaultWriteParam();
            IIOMetadata t = i.getDefaultImageMetadata(new ImageTypeSpecifier(m), p); Node root = t.getAsTree("javax_imageio_jpeg_image_1.0");
            List<IIOMetadataNode> n = new ArrayList<IIOMetadataNode>(); all(root, "componentSpec", n); n.get(0).setAttribute("HsamplingFactor", "2"); n.get(0).setAttribute("VsamplingFactor", "1");
            n.clear(); all(root, "dqtable", n); for (IIOMetadataNode x : n) x.setUserObject(table(q, step[k]));
            t.setFromTree("javax_imageio_jpeg_image_1.0", root); ByteArrayOutputStream b = new ByteArrayOutputStream(); i.setOutput(ImageIO.createImageOutputStream(b)); ImageOutputStream s = (ImageOutputStream) i.getOutput();
            i.write(null, new IIOImage(m, null, t), p); s.close(); byte[] d = b.toByteArray();
            /* from the tables on, both tables in one piece, as the camera has them in memory */
            int at = 2; ByteArrayOutputStream dq = new ByteArrayOutputStream(), rest = new ByteArrayOutputStream();
            for (;;) { int g = d[at + 1] & 255, l = (d[at + 2] & 255) << 8 | d[at + 3] & 255; if (g == 0xdb) dq.write(d, at + 4, l - 2); else if (g < 0xe0) rest.write(d, at, l + 2); at += l + 2; if (g == 0xda) break; }
            if (dq.size() != 130) throw new Error("tables: " + dq.size());
            OutputStream o = new FileOutputStream(new File(a[1], "" + k)); o.write(new byte[] { (byte) 0xff, (byte) 0xdb, 0, (byte) 132 }); dq.writeTo(o); rest.writeTo(o); o.write(d, at, d.length - at); o.close();
        }
    }
}
