import java.io.*;

/** Write one server tile's NBT in a fresh process or restore all of its slots in another. */
public final class ChestSave {
  public static void main(String[] args) throws Exception {
    gk chest = new gk();
    iq tag = new iq();
    if ("save".equals(args[0])) {
      chest.a(0, new fy(4, 5, 0));
      chest.a(26, new fy(4, 1, 0));
      chest.b(tag);
      try (DataOutputStream out = new DataOutputStream(new FileOutputStream(args[1]))) {
        tag.a(out);
      }
    } else {
      try (DataInputStream in = new DataInputStream(new FileInputStream(args[1]))) {
        tag.a(in);
        if (in.read() != -1) throw new IOException("trailing bytes");
      }
      chest.a(tag);
      for (int slot = 0; slot < chest.a(); slot++) {
        fy item = chest.d_(slot);
        if (item != null) System.out.println(slot + " " + item.c + " " + item.a);
      }
    }
  }
}
