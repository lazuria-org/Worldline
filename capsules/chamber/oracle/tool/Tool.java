package wl;

import static java.nio.charset.StandardCharsets.UTF_8;

import java.io.*;
import java.nio.file.*;
import java.security.*;
import java.util.*;
import java.util.concurrent.*;

class Tool extends Json {
  static final Path ROOT = Path.of(System.getProperty("wl.root")),
      CAPS = ROOT.resolve("capsules"),
      HERE = CAPS.resolve("chamber/oracle"),
      CAP = Path.of(System.getenv("CAPSULE_C")).toAbsolutePath().normalize(),
      CAPC = CAP.resolve("capc"),
      STORE = CAP.resolve("examples/storage/capsules"),
      TRANSFER = STORE.resolve("transfer");
  static final String PASS = "pass", FAIL = "fail", OPEN = "unresolved";

  static Path env(String key) {
    var s = System.getenv(key);
    require(s != null && !s.isEmpty(), "set " + key);
    return Path.of(s).toAbsolutePath();
  }

  static String status(int code) {
    return code == 0 ? PASS : code == 1 ? FAIL : OPEN;
  }

  static int verdict(Collection<?> statuses) {
    return statuses.contains(FAIL)
        ? 1
        : !statuses.isEmpty() && statuses.stream().allMatch(PASS::equals) ? 0 : 2;
  }

  record Result(Obj data, int code) {}

  static String read(Path p) throws IOException {
    return Files.readString(p);
  }

  static Obj load(Path p) throws IOException {
    return (Obj) parse(read(p));
  }

  static Obj data(String name) {
    try {
      return load(HERE.resolve(name));
    } catch (IOException e) {
      throw new UncheckedIOException(e);
    }
  }

  static void publish(Path p, Object o) throws IOException {
    Files.writeString(p, pretty(o) + "\n", StandardOpenOption.CREATE_NEW);
  }

  static MessageDigest sha() {
    try {
      return MessageDigest.getInstance("SHA-256");
    } catch (NoSuchAlgorithmException e) {
      throw new AssertionError(e);
    }
  }

  static byte[] bytes(String s) {
    return s.getBytes(UTF_8);
  }

  static String text(byte[] b) {
    return new String(b, UTF_8);
  }

  static String hex(byte[] b) {
    return HexFormat.of().formatHex(b);
  }

  static String digest(byte[] b) {
    return hex(sha().digest(b));
  }

  static String hash(Path p) throws IOException {
    return digest(Files.readAllBytes(p));
  }

  static String fingerprint(Object o) {
    return digest(bytes(canonical(o)));
  }

  static List<Path> children(Path dir) throws IOException {
    try (var list = Files.list(dir)) {
      return list.sorted().toList();
    }
  }

  static final class Temp implements AutoCloseable {
    final Path dir;

    Temp() throws IOException {
      dir = Files.createTempDirectory(Path.of("/dev/shm"), "wl-");
    }

    Path at(String name) {
      return dir.resolve(name);
    }

    public void close() throws IOException {
      try (var files = Files.walk(dir)) {
        for (Path p : files.sorted(Comparator.reverseOrder()).toList()) Files.deleteIfExists(p);
      }
    }
  }

  record Run(int code, byte[] stdout, byte[] stderr) {
    String out() {
      return text(stdout);
    }

    String err() {
      return text(stderr);
    }

    Run ok() throws IOException {
      if (code != 0) throw new IOException("command failed (" + code + "): " + err().strip());
      return this;
    }
  }

  static List<String> cmd(Object... args) {
    List<String> out = new ArrayList<>();
    for (Object arg : args) {
      if (arg instanceof Collection<?> a) for (Object x : a) out.add(x.toString());
      else out.add(arg.toString());
    }
    return out;
  }

  static int forward(Object... args) throws Exception {
    return new ProcessBuilder(cmd(args)).inheritIO().start().waitFor();
  }

  static void stop(Process p) {
    p.descendants().forEach(ProcessHandle::destroyForcibly);
    p.destroyForcibly();
  }

  static Run exec(Path dir, byte[] input, int seconds, Object... args) throws Exception {
    var pb = new ProcessBuilder(cmd(args));
    if (dir != null) pb.directory(dir.toFile());
    var p = pb.start();
    try (var pool = Executors.newVirtualThreadPerTaskExecutor()) {
      var out = pool.submit(p.getInputStream()::readAllBytes);
      var err = pool.submit(p.getErrorStream()::readAllBytes);
      try {
        try (var stream = p.getOutputStream()) {
          if (input != null) stream.write(input);
        }
        if (!p.waitFor(seconds, TimeUnit.SECONDS))
          throw new IOException("timeout running " + args[0]);
        return new Run(p.exitValue(), out.get(), err.get());
      } finally {
        if (p.isAlive()) stop(p);
      }
    }
  }

  static Run run(int seconds, Object... args) throws Exception {
    return exec(null, null, seconds, args);
  }

  static Path build(Temp tmp, String name) throws Exception {
    var file = tmp.at(name);
    if (!Files.isExecutable(file)) run(90, CAPC, "build", CAPS.resolve(name), file).ok();
    return file;
  }

  static void frame(OutputStream out, byte[] b) throws IOException {
    new DataOutputStream(out).writeInt(Integer.reverseBytes(b.length));
    out.write(b);
  }

  static byte[] frame(InputStream in) throws IOException {
    int n = Integer.reverseBytes(new DataInputStream(in).readInt());
    require(n >= 0 && n <= 64 * 1024 * 1024, "invalid frame size");
    byte[] b = in.readNBytes(n);
    require(b.length == n, "truncated frame");
    return b;
  }
}
