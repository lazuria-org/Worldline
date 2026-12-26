import java.io.*;
import java.lang.reflect.Field;
import java.nio.*;
import java.nio.file.*;
import java.util.*;

/** One stage of the official Beta 1.7.3 world generator per situation, called in the untouched server JAR. A situation is a
 *  line of whole numbers, read as judges read it: whatever is missing is 0. */
public final class GameStages {
  static final sun.misc.Unsafe UNSAFE;
  static {
    try {
      Field f = sun.misc.Unsafe.class.getDeclaredField("theUnsafe");
      f.setAccessible(true);
      UNSAFE = (sun.misc.Unsafe) f.get(null);
    } catch (Exception e) { throw new Error(e); }
  }

  static long[] numbers(byte[] s, int count) {
    long[] out = new long[count];
    int at = 0;
    for (int k = 0; k < count; k++) {
      while (at < s.length && !(s[at] >= '0' && s[at] <= '9')) at++;
      boolean minus = at > 0 && at < s.length && s[at - 1] == '-';
      for (; at < s.length && s[at] >= '0' && s[at] <= '9'; at++) out[k] = out[k] * 10 + (s[at] - '0');
      if (minus) out[k] = -out[k];
    }
    return out;
  }

  static int chunk(long v) { return (int) (v % 1_000_000); }
  static int within(long v, int n) { return (int) Math.floorMod(v, (long) n); }

  static byte[] doubles(double[]... all) {
    int n = 0;
    for (double[] d : all) n += d.length;
    ByteBuffer b = ByteBuffer.allocate(n * 8).order(ByteOrder.LITTLE_ENDIAN);
    for (double[] d : all) for (double v : d) b.putDouble(v);
    return b.array();
  }

  /** A sum for each column, so that a difference says where it is. */
  static byte[] columns(byte[] blocks) {
    ByteBuffer b = ByteBuffer.allocate(1024).order(ByteOrder.LITTLE_ENDIAN);
    for (int c = 0; c < 256; c++) {
      int h = 0x811c9dc5;
      for (int y = 0; y < 128; y++) h = (h ^ (blocks[c * 128 + y] & 255)) * 16777619;
      b.putInt(h);
    }
    return b.array();
  }

  static dj world(long seed) throws Exception { /* only what the generator reads: a seed and its climate */
    dj w = (dj) UNSAFE.allocateInstance(dj.class);
    w.x = new ct(seed, "w");
    os provider = os.a(0);
    UNSAFE.putObject(w, UNSAFE.objectFieldOffset(dj.class.getDeclaredField("t")), provider);
    provider.b = new ph(w);
    return w;
  }

  static Object field(Object of, String name) throws Exception {
    Field f = of.getClass().getDeclaredField(name);
    f.setAccessible(true);
    return f.get(of);
  }

  static byte[] ground(long seed, int cx, int cz, boolean caves) throws Exception {
    dj w = world(seed);
    pk g = new pk(w, seed);
    byte[] blocks = new byte[32768];
    gs[] biomes = w.t.b.a((gs[]) null, cx * 16, cz * 16, 16, 16);
    ((Random) field(g, "j")).setSeed((long) cx * 341873128712L + (long) cz * 132897987541L);
    g.a(cx, cz, blocks, biomes, w.t.b.a);
    g.a(cx, cz, blocks, biomes);
    if (caves) ((dy) field(g, "u")).a(g, w, cx, cz, blocks);
    return blocks;
  }

  static byte[] answer(String stage, byte[] s) throws Exception {
    long[] n = numbers(s, 24);
    switch (stage) {
      case "java_random": {
        Random r = new Random(n[0]);
        StringBuilder out = new StringBuilder();
        for (int i = 1; i < n.length; i++) {
          int bound = (int) (n[i] % 2147483648L);
          out.append(bound > 0 ? r.nextInt(bound) + " " : bound == 0 ? r.nextLong() + " "
              : bound % 2 == 0 ? Float.floatToIntBits(r.nextFloat()) + " " : Double.doubleToLongBits(r.nextDouble()) + " ");
        }
        return out.toString().getBytes("UTF-8");
      }
      case "java_math": {
        ByteBuffer b = ByteBuffer.allocate(24 * 12).order(ByteOrder.LITTLE_ENDIAN);
        for (long v : n) {
          double at = v == Long.MIN_VALUE ? Double.NaN : v / 1000.0;
          b.putFloat(fq.a((float) at)).putFloat(fq.b((float) at)).putInt(fq.b(at));
        }
        return b.array();
      }
      case "noise": {
        double step = 684.412 / (1 + within(n[5], 160));
        int high = 1 + within(n[2], 17);
        return doubles(new mp(new Random(n[0]), 1 + within(n[1], 16)).a(null, chunk(n[3]) * 4, 10.0, chunk(n[4]) * 4, 5, high, 5, step, step, step),
            new mq(new Random(n[0]), 1 + within(n[1], 4)).a(null, chunk(n[3]) * 16, chunk(n[4]) * 16, 4, 4, step / 1000, step / 1000, 1.0 / (1 + within(n[2], 4))));
      }
      case "climate": {
        dj w = world(n[0]);
        int side = 1 + within(n[3], 16);
        gs[] found = w.t.b.a((gs[]) null, chunk(n[1]) * 16, chunk(n[2]) * 16, side, side);
        List<gs> order = Arrays.asList(gs.a, gs.b, gs.c, gs.d, gs.e, gs.f, gs.g, gs.h, gs.i, gs.j, gs.k);
        double[] biome = new double[found.length];
        for (int i = 0; i < found.length; i++) biome[i] = order.indexOf(found[i]);
        return doubles(w.t.b.a, w.t.b.b, biome);
      }
      case "caves": {
        byte[] b = new byte[32768];
        for (int x = 0; x < 16; x++) for (int z = 0; z < 16; z++) for (int y = 0; y < 128; y++)
          b[(x * 16 + z) * 128 + y] = (byte) (y == 0 ? 7 : y >= 50 && y < 64 && (x / 4 + z / 4) % 5 == 4 ? 9 : y < 60 ? 1 : y < 90 ? 3 : y == 90 ? 2 : 0);
        if (n[3] != 0) b[(within(n[3], 16) * 16 + within(n[3] >> 4, 16)) * 128 + 1 + within(n[3] >> 8, 126)] = 9;
        dj w = world(n[0]);
        new lt().a(null, w, chunk(n[1]), chunk(n[2]), b);
        return columns(b);
      }
      case "ground": return columns(ground(n[0], chunk(n[1]), chunk(n[2]), false));
      case "land": return columns(ground(n[0], chunk(n[1]), chunk(n[2]), true));
      case "terrain": { // the hash a trace has for a chunk that nothing grew on yet
        java.security.MessageDigest d = java.security.MessageDigest.getInstance("SHA-256");
        d.update(ground(n[0], chunk(n[1]), chunk(n[2]), true));
        return String.format("%016x", ByteBuffer.wrap(d.digest(new byte[16384])).getLong()).getBytes("UTF-8");
      }
      default: throw new IllegalArgumentException(stage);
    }
  }

  static void write(DataOutputStream out, byte[] b) throws IOException {
    out.writeInt(Integer.reverseBytes(b.length));
    out.write(b);
  }

  public static void main(String[] a) throws Exception {
    PrintStream quiet = System.out;
    System.setOut(System.err); // the game talks while it loads
    try (DataInputStream in = new DataInputStream(new BufferedInputStream(Files.newInputStream(Paths.get(a[1]))));
        DataOutputStream out = new DataOutputStream(new BufferedOutputStream(Files.newOutputStream(Paths.get(a[2]))))) {
      write(out, a[3].getBytes("UTF-8"));
      while (in.available() > 0) {
        byte[] s = new byte[Integer.reverseBytes(in.readInt())];
        in.readFully(s);
        write(out, answer(a[0], s));
      }
    }
    quiet.flush();
  }
}
