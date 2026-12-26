import java.io.*;
import java.lang.reflect.*;
import java.util.*;

/** One tank: chunks -2 to 2 of the official World, with nothing around them. */
public final class TankWorld extends dj {
  static bl around; // World asks for its chunks before its own fields are ready
  static long chance; // the first of five seeds: World.rand, the random ticks, Math.random, entities, containers
  static final Random MATH;
  static {
    try {
      Field f = Class.forName("java.lang.Math$RandomNumberGeneratorHolder").getDeclaredField("randomNumberGenerator");
      f.setAccessible(true);
      MATH = (Random) f.get(null);
      gg.a(); // the first thing the server's main does: it makes every block and item
    } catch (ReflectiveOperationException e) { throw new Error(e); }
  }

  /** The seed of a generator that the game would seed with the clock. */
  public static long seed(String owner) {
    switch (owner) {
      case "lq": return chance + 3 + (Integer) get(lq.class, null, "a") - 1;
      case "ej": return chance + 3;
      case "ak": return chance + 2;
      case "kh": return chance + 1;
      default: return 0;
    }
  }

  static Object get(Class<?> c, Object of, String name) {
    try { Field f = c.getDeclaredField(name); f.setAccessible(true); return f.get(of); } catch (ReflectiveOperationException e) { throw new Error(e); }
  }
  static void set(Class<?> c, Object of, String name, Object value) {
    try { Field f = c.getDeclaredField(name); f.setAccessible(true); f.set(of, value); } catch (ReflectiveOperationException e) { throw new Error(e); }
  }

  static final class Chunks implements bl {
    final hi[] of = new hi[25];
    hi none;
    public boolean a(int x, int z) { return x >= -2 && x <= 2 && z >= -2 && z <= 2; }
    public hi b(int x, int z) { return a(x, z) ? of[(x + 2) * 5 + z + 2] : none; }
    public hi c(int x, int z) { return b(x, z); }
    public void a(bl from, int x, int z) { }
    public boolean a(boolean all, pj progress) { return true; }
    public boolean a() { return false; }
    public boolean b() { return false; }
  }

  static final class Unsaved implements om {
    final ct info;
    Unsaved(long seed) { info = new ct(seed, "tank"); }
    public ct c() { return info; }
    public void b() { }
    public an a(os provider) { return null; }
    public void a(ct info, List players) { }
    public void a(ct info) { }
    public fl d() { return null; }
    public void e() { }
    public File b(String name) { return null; }
  }

  final class Ears implements jp { // who arrives in the world is written down and leaves at once
    public void a(int x, int y, int z) { }
    public void a(int x, int y, int z, int a, int b, int c) { }
    public void a(String s, double x, double y, double z, float a, float b) { }
    public void a(String s, double x, double y, double z, double a, double b, double c) { }
    public void a(lq e) {
      arrives(e);
      b.remove(e);
      TankWorld.this.c(gone(e.aP), gone(e.aR)).b(e);
    }
    void arrives(lq e) {
      out.append("+ ").append(name(e));
      for (double v : new double[] {e.aP, e.aQ, e.aR, e.aS, e.aT, e.aU}) out.append(' ').append(Long.toHexString(Double.doubleToRawLongBits(v)));
      if (e instanceof ez) { fy s = ((ez) e).a; out.append(' ').append(s.c).append(' ').append(s.a).append(' ').append(s.h()); }
      if (e instanceof gl) out.append(' ').append(((gl) e).a);
      out.append('\n');
    }
    String name(lq e) { return e instanceof ez ? "item" : e instanceof gl ? "sand" : e instanceof c ? "lightning" : e.getClass().getName(); }
    int gone(double at) { return fq.b(at / 16.0); }
    public void b(lq e) { }
    public void a() { }
    public void a(String s, int x, int y, int z) { }
    public void a(int x, int y, int z, jh t) { }
    public void a(em p, int a, int b, int c, int d, int e) { }
  }

  @Override public boolean a(lq bolt) { ((Ears) ((List<?>) u).get(0)).arrives(bolt); return true; } // lightning is kept apart from the rest

  final StringBuilder out = new StringBuilder();
  final Chunks chunks = (Chunks) v;
  final byte[][] blocks = new byte[25][], meta = new byte[25][], sky = new byte[25][], lit = new byte[25][];

  TankWorld(long seed) {
    super(new Unsaved(seed), "tank", seed, os.a(0));
    for (int i = 0; i < 25; i++) chunks.of[i] = new hi(this, new byte[32768], i / 5 - 2, i % 5 - 2);
    chunks.none = new hg(this, new byte[32768], 0, 0);
    a(false, false); // nobody spawns by himself
    a(new Ears());
    r.setSeed(chance);
    set(dj.class, this, "Q", r.nextInt(12000));
    set(dj.class, this, "g", new Random(chance + 1).nextInt());
    MATH.setSeed(chance + 2);
    set(lq.class, null, "a", 0);
    ((List<?>) get(by.class, null, "b")).clear();
    ((Random) get(ej.class, null, "b")).setSeed(chance + 3);
    for (na block : na.m)
      for (Class<?> c : new Class<?>[] {e.class, lz.class, pa.class}) if (c.isInstance(block)) ((Random) get(c, block, "a")).setSeed(chance + 4 + block.bn);
    keep();
  }

  @Override protected bl b() { return around; }

  void keep() {
    for (int i = 0; i < 25; i++) {
      hi c = chunks.of[i];
      blocks[i] = c.b.clone(); meta[i] = c.e.a.clone(); sky[i] = c.f.a.clone(); lit[i] = c.g.a.clone();
    }
  }

  static long state(Random r) { return ((java.util.concurrent.atomic.AtomicLong) get(Random.class, r, "seed")).get(); }
  static long mix(long h, long v) { return (h ^ v) * 0x100000001b3L; }
  static int half(byte[] a, int i) { return a[i >> 1] >> (i & 1) * 4 & 15; }

  /** What is not as it was after the step before. */
  void report(char op) {
    ct w = q();
    long pending = 0;
    TreeSet<?> later = (TreeSet<?>) get(dj.class, this, "E");
    for (Object o : later) { ki k = (ki) o; pending += mix(mix(mix(mix(mix(0xcbf29ce484222325L, k.a), k.b), k.c), k.d), k.e); }
    out.append(op).append(' ').append(Long.toHexString(state(r))).append(' ').append(Long.toHexString(state(MATH))).append(' ')
        .append(get(dj.class, this, "g")).append(' ').append(get(dj.class, this, "Q")).append(' ').append(f).append(' ')
        .append(w.m()).append(w.l() ? '+' : '-').append(' ').append(w.k()).append(w.j() ? '+' : '-').append(' ')
        .append(later.size()).append(' ').append(Long.toHexString(pending)).append('\n');
    int moved = 0, lights = 0;
    long cells = 0xcbf29ce484222325L, light = cells;
    for (int i = 0; i < 25; i++) {
      hi c = chunks.of[i];
      boolean same = Arrays.equals(blocks[i], c.b) && Arrays.equals(meta[i], c.e.a), dim = Arrays.equals(sky[i], c.f.a) && Arrays.equals(lit[i], c.g.a);
      for (int k = 0; k < 32768 && !(same && dim); k++) {
        int x = (i / 5 - 2) * 16 + (k >> 11), y = k & 127, z = (i % 5 - 2) * 16 + (k >> 7 & 15);
        int id = c.b[k] & 255, m = half(c.e.a, k), s = half(c.f.a, k), l = half(c.g.a, k);
        if (blocks[i][k] != c.b[k] || half(meta[i], k) != m) {
          if (moved++ < 64) out.append(' ').append(x).append(' ').append(y).append(' ').append(z).append(' ').append(id).append(' ').append(m).append('\n');
          cells = mix(mix(mix(mix(mix(cells, x), y), z), id), m);
        }
        if (half(sky[i], k) != s || half(lit[i], k) != l) { lights++; light = mix(mix(mix(mix(mix(light, x), y), z), s), l); }
      }
    }
    if (moved > 0) out.append("= ").append(moved).append(' ').append(Long.toHexString(cells)).append('\n');
    if (lights > 0) out.append("* ").append(lights).append(' ').append(Long.toHexString(light)).append('\n');
    if (moved + lights > 0) keep();
  }

  static byte[] text;
  static int at;
  static int number() { // the next number before anything that is not one; else 0
    while (at < text.length && text[at] == ' ') at++;
    boolean minus = at < text.length && text[at] == '-';
    if (minus) at++;
    int n = 0;
    for (; at < text.length && text[at] >= '0' && text[at] <= '9'; at++) n = n * 10 + (text[at] - '0');
    return minus ? -n : n;
  }
  static int within(int n) { return Math.floorMod(number(), n); }
  static int side() { int v = within(80); return v < 48 ? v : v - 80; }
  /** One more on every side than there is world. */
  static int beyond(int n, int past) { int v = within(n + 2); return v <= past ? v : v - n - 2; }
  static int wide() { return beyond(80, 48); }
  static int high() { return beyond(128, 128); }

  /** The palette is pairs `block:kinds`, where kinds is how many values of its data a situation may use. */
  public static byte[] answer(String palette, byte[] situation) throws Exception {
    String[] pairs = palette.trim().split(" +");
    int[] id = new int[pairs.length], kinds = new int[256];
    for (int i = 0; i < id.length; i++) { String[] p = pairs[i].split(":"); kinds[id[i] = Integer.parseInt(p[0])] = Integer.parseInt(p[1]); }
    text = situation; at = 0;
    int seed = 0;
    chance = 0;
    if (at < text.length && text[at] == 'w') { at++; seed = number(); chance = number(); }
    around = new Chunks();
    TankWorld w = new TankWorld(seed);
    ba.a(); cz.a();
    try {
      while (at < text.length) {
        char op = (char) text[at++];
        switch (op) {
          case 'y': { ct i = w.q(); i.a((long) within(1 << 20)); i.b(within(2) != 0); i.c(within(1 << 20)); i.a(within(2) != 0); i.b(within(1 << 20)); for (String n : new String[] {"i", "j"}) set(dj.class, w, n, i.l() ? 1f : 0f); for (String n : new String[] {"k", "l"}) set(dj.class, w, n, i.j() ? 1f : 0f); break; }
          case 'f': {
            int x = side(), y = within(128), z = side(), dx = within(80), dy = within(128), dz = within(80), b = id[within(id.length)], m = within(kinds[b]);
            for (int i = x; i <= x + dx && i < 48; i++) for (int k = z; k <= z + dz && k < 48; k++) for (int j = y; j <= y + dy && j < 128; j++) {
              hi c = w.c(i >> 4, k >> 4);
              c.b[(i & 15) << 11 | (k & 15) << 7 | j] = (byte) b;
              c.e.a(i & 15, j, k & 15, m);
            }
            w.keep();
            break;
          }
          case 'l':
            for (hi c : w.chunks.of) { Arrays.fill(c.f.a, (byte) 0); Arrays.fill(c.g.a, (byte) 0); c.b(); }
            while (w.f()) { }
            w.report(op);
            break;
          case 'p': { int x = wide(), y = high(), z = wide(), b = id[within(id.length)]; w.b(x, y, z, b, within(kinds[b])); while (w.f()) { } w.report(op); break; }
          case 'q': { int x = wide(), y = high(), z = wide(); w.e(x, y, z, id[within(id.length)]); while (w.f()) { } w.report(op); break; }
          case 'm': { int x = wide(), y = high(), z = wide(); w.c(x, y, z, within(Math.max(1, kinds[w.a(x, y, z)]))); while (w.f()) { } w.report(op); break; }
          case 'u': { int x = wide(), y = high(), z = wide(); na b = na.m[w.a(x, y, z)]; if (b != null) b.a(w, x, y, z, (em) null); while (w.f()) { } w.report(op); break; }
          case 'a': { dl p = (dl) unsafe().allocateInstance(dl.class); p.aP = side() + 0.5; p.aQ = within(128); p.aR = side() + 0.5; if (w.d.size() < 4) w.d.add(p); break; }
          case 't':
            for (int n = within(200); n > 0; n--) { ba.a(); cz.a(); w.h(); while (w.f()) { } w.e(); w.report(op); }
            break;
          default:
        }
      }
    } catch (RuntimeException | StackOverflowError e) {
      if (System.getenv("TANK_WHY") != null) e.printStackTrace();
      w.out.append("!\n");
    }
    if (w.out.length() == 0) w.out.append(".\n");
    return w.out.toString().getBytes("UTF-8");
  }

  static sun.misc.Unsafe unsafe() { return (sun.misc.Unsafe) get(sun.misc.Unsafe.class, null, "theUnsafe"); }
}
