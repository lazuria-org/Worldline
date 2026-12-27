/* Projection runs require independent VMs. Only the driver receives the input rows.
 * The expectation table stays in the parent and is passed to the native judge. */
static void verify_kit(void) {
  need(!run(words("sha256sum --status -c SHA256SUMS"), kit, NULL, NULL, NULL), "damaged Worldline kit");
}
static int consumer(int argc, char **argv) {
  verify_kit();
  if (argc == 2 && eq(argv[1], "version")) {
    puts("worldline-v1");
    return 0;
  }
  if (argc >= 2 && eq(argv[1], "playtest")) {
    argv[1] = (char *)path(kit, "playtest");
    execv(argv[1], argv + 1);
    return 101;
  }
  need(argc == 4 && eq(argv[1], "check"),
       "usage: wl version | wl playtest ... | wl check PRODUCT.jar PROBE.jar");
  need(getenv("JAVA_HOME") && *getenv("JAVA_HOME"), "set JAVA_HOME to the test JDK");
  T home = absolute(env("JAVA_HOME")), java = path(home, "bin/java"), vm = path(home, "lib/server/libjvm.so");
  if (!regular(vm))
    vm = path(home, "jre/lib/amd64/server/libjvm.so");
  STRS(k, "JAVA_TOOL_OPTIONS", "_JAVA_OPTIONS", "JDK_JAVA_OPTIONS", "CLASSPATH") unsetenv(k);
  T data = "src/playtest/resources";
  if (!exists("src/playtest") && directory("worldline")) {
    fputs("Legacy v1 inputs. Move both TSV files to src/playtest/resources.\n", stderr);
    data = "worldline";
  }
  need(regular(argv[2]) && regular(argv[3]) && regular(path(data, "moments.tsv")) &&
           regular(path(data, "expected.tsv")),
       "incomplete run");
  char *dir = fmt("/dev/shm/wl-observe-XXXXXXXX");
  need(mkdtemp(dir), "cannot create projection directory");
  staging = dir;
  atexit(cleanup);
  copy_file(argv[2], path(dir, "product.jar"));
  copy_file(argv[3], path(dir, "driver.jar"));
  STRS(k, "moments.tsv", "expected.tsv") copy_file(path(data, k), path(dir, k));
  STRS(k, "probe.jar", "suite", "SHA256SUMS") copy_file(path(kit, k), path(dir, k));
  need(!chmod(path(dir, "suite"), 0700), "cannot prepare judge");
  verify_kit();
  STRS(k, "probe.jar", "suite", "SHA256SUMS")
  need(eq(filehash(path(kit, k)), filehash(path(dir, k))), "kit changed while preparing projection");
  need(!chdir(dir), dir);
  J receipt = D();
  STRS(f, java, path(home, "release"), vm, "product.jar", "driver.jar", "probe.jar", "suite", "moments.tsv",
       "expected.tsv", "SHA256SUMS")
  set(receipt, f, S_(filehash(f)));
  STRS(rep, "one", "two") {
    need(!mkdir(rep, 0700), rep);
    copy_file("moments.tsv", path(rep, "moments.tsv"));
    J record = L(S_("timeout"), S_("30"), S_(java), S_("-cp"),
                 S_("../probe.jar:../driver.jar:../product.jar"), S_("worldline.Recorder"));
    need(!run(record, rep, NULL, "/dev/stderr", NULL), "incomplete run");
  }
  KEY(f, receipt) {
    need(eq(s(receipt, f), filehash(f)), "projection inputs changed during execution");
    printf("%s  %s\n", s(receipt, f), f);
  }
  STRS(f, "one/observed", "two/observed") printf("%s  %s\n", filehash(f), f);
  need(!fflush(stdout), "output failure");
  int code = run(words("./suite moments.tsv expected.tsv one/observed two/observed"), NULL, NULL, NULL, NULL);
  return code == 0 || code == 1 ? code : 2;
}
