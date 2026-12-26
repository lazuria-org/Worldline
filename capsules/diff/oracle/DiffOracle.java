import java.io.ByteArrayOutputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import worldline.testkit.DomainTraceDiff;
import worldline.testmodel.EvidenceDomain;

/** Worldline 2's comparator over every situation: an expected trace, a NUL and the actual one. */
public final class DiffOracle {
  public static void main(String[] a) throws Exception {
    ByteBuffer in = ByteBuffer.wrap(Files.readAllBytes(Paths.get(a[0]))).order(ByteOrder.LITTLE_ENDIAN);
    ByteArrayOutputStream out = new ByteArrayOutputStream();
    put(out, a[2] + ", java " + System.getProperty("java.version"));
    while (in.hasRemaining()) {
      byte[] bytes = new byte[in.getInt()];
      in.get(bytes);
      String s = new String(bytes, StandardCharsets.UTF_8);
      int cut = s.indexOf('\0');
      put(out, DomainTraceDiff.compare(EvidenceDomain.SERVER_SIMULATION, "left", cut < 0 ? s : s.substring(0, cut),
          "right", cut < 0 ? "" : s.substring(cut + 1)).render());
    }
    Files.write(Paths.get(a[1]), out.toByteArray());
  }

  private static void put(ByteArrayOutputStream out, String text) {
    byte[] bytes = text.getBytes(StandardCharsets.UTF_8);
    out.writeBytes(ByteBuffer.allocate(4).order(ByteOrder.LITTLE_ENDIAN).putInt(bytes.length).array());
    out.writeBytes(bytes);
  }
}
