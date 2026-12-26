package wl;

import java.io.*;
import java.nio.file.*;
import java.util.*;

/** Draw questions close to a common centre, including the edges of the play volume. */
final class Situations extends Tool {
  final List<Integer> kinds = new ArrayList<>(), solid = new ArrayList<>();

  Situations(Path capsule) throws IOException {
    var palette = capsule.toString().equals("world")
        ? WorldMoments.palette() : read(capsule.resolve("palette")).strip();
    require(palette.matches("\\d+:\\d+( \\d+:\\d+)*"), "invalid palette");
    for (var pair : palette.split(" ")) {
      var p = pair.split(":");
      require(Integer.parseInt(p[1]) >= 1 && Integer.parseInt(p[1]) <= 16, "invalid kinds");
      if (Set.of(1, 2, 3, 4, 5, 24, 87).contains(Integer.parseInt(p[0]))) solid.add(kinds.size());
      kinds.add(Integer.parseInt(p[1]));
    }
    if (solid.isEmpty()) solid.add(kinds.size() - 1);
  }

  static String near(Draw r, int[] centre, int far) {
    int[] p = centre.clone();
    for (int i = 0; i < 3; i++) p[i] += r.below(2 * far + 1) - far;
    return WorldMoments.point(p);
  }

  String block(Draw r) {
    int i = r.below(kinds.size());
    return i + " " + (r.chance(.7) ? r.below(kinds.get(i)) : 0);
  }

  String draw(long seed) {
    var r = new Draw(seed);
    int[] c = {r.below(16), 8 + r.below(92), r.below(16)};
    if (r.chance(.15))
      c = new int[] {r.pick(-32, -17, 0, 15, 47), r.pick(1, 2, 125, 127), r.pick(-32, 0, 47)};
    var out = new StringBuilder("w" + (r.below(198) - 99) + " " + r.below(65536));
    if (r.chance(.5))
      out.append(
          "y"
              + r.below(24000)
              + " "
              + r.below(2)
              + " "
              + r.below(300)
              + " "
              + r.below(2)
              + " "
              + r.below(300));
    if (r.chance(.85))
      out.append(
          "f-32 0 -32 79 "
              + Math.max(0, c[1] - 1 - r.below(3))
              + " 79 "
              + solid.get(r.below(solid.size()))
              + " 0");
    for (int i = r.below(6); i > 0; i--)
      out.append(
          "f"
              + near(r, c, 4)
              + " "
              + r.below(6)
              + " "
              + r.below(4)
              + " "
              + r.below(6)
              + " "
              + block(r));
    out.append('l');
    for (int i = r.pick(0, 0, 1, 1, 2); i > 0; i--) out.append("a" + near(r, c, 8));
    for (int i = 2 + r.below(13); i > 0; i--)
      out.append(
          switch ("pppqqmuut".charAt(r.below(9))) {
            case 'p' -> "p" + near(r, c, 4) + " " + block(r);
            case 'q' -> "q" + near(r, c, 4) + " " + r.below(kinds.size());
            case 'm' -> "m" + near(r, c, 4) + " " + r.below(16);
            case 'u' -> "u" + near(r, c, 2);
            default -> "t" + r.pick(1, 2, 5, 11, 20);
          });
    return out + "t" + r.pick(1, 3, 12, 40);
  }

  void generate(int count, long seed, Path folder) throws IOException {
    require(count >= 0, "negative situation count");
    Files.createDirectories(folder);
    for (int i = 0; i < count; i++)
      Files.writeString(
          folder.resolve("%05d".formatted(i)),
          draw(Math.addExact(Math.multiplyExact(seed, 1000003L), i)),
          StandardOpenOption.CREATE_NEW);
  }

  static void unpack(Path cases, Path folder) throws IOException {
    var questions = new ArrayList<byte[]>();
    try (var in = new BufferedInputStream(Files.newInputStream(cases))) {
      frame(in);
      while (in.available() > 0) {
        questions.add(frame(in));
        frame(in);
      }
    }
    for (int i = 0; i < questions.size(); i++)
      Files.write(
          folder.resolve("kept%03d".formatted(i)), questions.get(i), StandardOpenOption.CREATE_NEW);
  }
}
