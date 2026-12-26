import java.io.*;
import java.nio.file.*;
import java.util.*;

/** The order of a java.util.HashSet itself, for keys with the hashCode of the game's. */
public final class SetOrder {
  static final class Key {
    final int x, y, z, code;
    Key(int x, int y, int z, int code) { this.x = x; this.y = y; this.z = z; this.code = code; }
    @Override public int hashCode() { return code; }
    @Override public boolean equals(Object o) { Key k = (Key) o; return k.x == x && k.y == y && k.z == z; }
  }
  static byte[] s;
  static int at;
  static long number() {
    while (at < s.length && !(s[at] >= '0' && s[at] <= '9')) at++;
    boolean minus = at > 0 && at < s.length && s[at - 1] == '-';
    long v = 0;
    for (; at < s.length && s[at] >= '0' && s[at] <= '9'; at++) v = v * 10 + (s[at] - '0');
    return minus ? -v : v;
  }
  static Key chunk(int x, int z) { return new Key(x, 0, z, (x < 0 ? 1 << 31 : 0) | (x & 32767) << 16 | (z < 0 ? 32768 : 0) | z & 32767); }

  static String answer() {
    HashSet<Key> set = new HashSet<>();
    StringBuilder out = new StringBuilder();
    at = 0;
    for (int group = 0; group < 40 && at < s.length; group++) {
      int how = (int) (number() & 3), x = (int) (number() % 1000000), y = (int) (number() & 127), z = (int) (number() % 1000000), far = y % 10, fresh = 0;
      if (how == 2) set.clear();
      else if (how == 1) { for (int i = x - far; i <= x + far; i++) for (int k = z - far; k <= z + far; k++) if (set.add(chunk(i, k))) fresh++; }
      else if (set.add(new Key(x, y, z, x * 8976890 + y * 981131 + z))) fresh++;
      int sum = 0x811c9dc5;
      for (Key k : set) sum = (((sum ^ k.x) * 16777619 ^ k.y) * 16777619 ^ k.z) * 16777619;
      out.append(fresh).append(' ').append(set.size()).append(' ').append(Integer.toHexString(sum)).append('\n');
    }
    return out.length() == 0 ? "." : out.toString();
  }

  static void write(DataOutputStream out, String t) throws IOException {
    byte[] b = t.getBytes("UTF-8");
    out.writeInt(Integer.reverseBytes(b.length));
    out.write(b);
  }
  public static void main(String[] a) throws Exception {
    try (DataInputStream in = new DataInputStream(new BufferedInputStream(Files.newInputStream(Paths.get(a[0]))));
        DataOutputStream out = new DataOutputStream(new BufferedOutputStream(Files.newOutputStream(Paths.get(a[1]))))) {
      write(out, "java.util.HashSet of Java " + System.getProperty("java.runtime.version"));
      while (in.available() > 0) { s = new byte[Integer.reverseBytes(in.readInt())]; in.readFully(s); write(out, answer()); }
    }
  }
}
