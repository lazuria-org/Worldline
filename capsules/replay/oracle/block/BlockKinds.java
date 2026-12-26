import java.io.*;
import java.lang.reflect.Field;
import java.nio.file.*;
import java.util.*;

/** What the official Beta 1.7.3 server says of the sixteen blocks from a number on, and of what they are made of. */
public final class BlockKinds {
  static final List<hj> MATERIALS = new ArrayList<>();

  static int[] burning(String name) throws Exception {
    Field f = na.as.getClass().getDeclaredField(name);
    f.setAccessible(true);
    return (int[]) f.get(na.as);
  }
  static int bit(boolean b) { return b ? 1 : 0; }

  static String block(int id) throws Exception {
    na b = na.m[id];
    if (b == null) return "0 0 0 0 0 0 0 0 0 0 0 0 0 0 0";
    return Float.floatToRawIntBits(b.bo) + " " + Float.floatToRawIntBits(b.bp) + " " + Float.floatToRawIntBits(b.bB) + " " + na.q[id] + " "
        + na.s[id] + " " + burning("a")[id] + " " + burning("b")[id] + " " + b.c() + " " + MATERIALS.indexOf(b.bA) + " " + b.e() + " 1 "
        + bit(na.n[id]) + " " + bit(na.t[id]) + " " + bit(b.a()) + " " + bit(b.b());
  }
  static String material(int i) {
    hj m = MATERIALS.get(i);
    return bit(m.d()) + " " + bit(m.a()) + " " + bit(m.c()) + " " + bit(m.b()) + " " + bit(m.e()) + " " + bit(m.g()) + " " + bit(m.h()) + " " + bit(m.i()) + " " + m.j();
  }

  static void write(DataOutputStream out, String s) throws IOException {
    byte[] b = s.getBytes("UTF-8");
    out.writeInt(Integer.reverseBytes(b.length));
    out.write(b);
  }

  public static void main(String[] a) throws Exception {
    System.setOut(System.err); // the game talks while it loads
    gg.a();
    for (Field f : hj.class.getFields()) if (f.getType() == hj.class) MATERIALS.add((hj) f.get(null));
    try (DataInputStream in = new DataInputStream(new BufferedInputStream(Files.newInputStream(Paths.get(a[0]))));
        DataOutputStream out = new DataOutputStream(new BufferedOutputStream(Files.newOutputStream(Paths.get(a[1]))))) {
      write(out, a[2]);
      while (in.available() > 0) {
        byte[] s = new byte[Integer.reverseBytes(in.readInt())];
        in.readFully(s);
        int from = 0;
        for (byte c : s) if (c >= '0' && c <= '9') from = from * 10 + (c - '0') & 255;
        StringBuilder said = new StringBuilder();
        for (int i = from; i < from + 16; i++) {
          na b = na.m[i & 255];
          said.append(block(i & 255)).append(" | ").append(material(b == null ? 0 : MATERIALS.indexOf(b.bA))).append('\n');
        }
        write(out, said.toString());
      }
    }
  }
}
