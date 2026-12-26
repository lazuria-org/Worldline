import static java.nio.charset.StandardCharsets.US_ASCII;

import java.io.*;
import java.nio.file.*;
import java.security.MessageDigest;
import java.util.HexFormat;

/** Reference answers use the JDK provider. The first frame records its identity. */
class Hashes {
  static void answer(DataOutputStream out, String value) throws IOException {
    byte[] bytes = value.getBytes(US_ASCII);
    out.writeInt(Integer.reverseBytes(bytes.length));
    out.write(bytes);
  }

  public static void main(String[] args) throws Exception {
    var sha = MessageDigest.getInstance("SHA-256");
    try (var in =
            new DataInputStream(new BufferedInputStream(Files.newInputStream(Path.of(args[0]))));
        var out =
            new DataOutputStream(
                new BufferedOutputStream(Files.newOutputStream(Path.of(args[1]))))) {
      answer(out, "java SHA-256 " + sha.getProvider().getName() + ", " + Runtime.version());
      byte[] buffer = new byte[8192];
      while (in.available() > 0) {
        long remaining = Integer.toUnsignedLong(Integer.reverseBytes(in.readInt()));
        while (remaining > 0) {
          int n = (int) Math.min(buffer.length, remaining);
          in.readFully(buffer, 0, n);
          sha.update(buffer, 0, n);
          remaining -= n;
        }
        answer(out, HexFormat.of().formatHex(sha.digest()));
      }
    }
  }
}
