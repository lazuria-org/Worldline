import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import worldline.testkit.DomainTraceDiff;
import worldline.testmodel.EvidenceDomain;

/** Worldline 2's own comparator over every pair of a folder: DiffOracle DIR COUNT OUT. */
public final class DiffOracle {
  public static void main(String[] a) throws Exception {
    StringBuilder out = new StringBuilder();
    for (int i = 0; i < Integer.parseInt(a[1]); i++)
      out.append("# ").append(i).append('\n').append(DomainTraceDiff.compare(EvidenceDomain.SERVER_SIMULATION, "left",
          Files.readString(Paths.get(a[0], i + ".a"), StandardCharsets.UTF_8), "right",
          Files.readString(Paths.get(a[0], i + ".b"), StandardCharsets.UTF_8)).render());
    Files.writeString(Paths.get(a[2]), out);
  }
}
