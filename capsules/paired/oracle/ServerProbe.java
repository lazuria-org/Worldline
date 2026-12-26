import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;
import java.util.Map;

/** Both observations use the same game JVM and Worldline 2 lockstep launcher. */
final class ServerProbe {
    public static void main(String[] args) throws Exception {
        Path root = Path.of("").toAbsolutePath();
        Path classes = root.resolve(".worldline/lockstep/classes");
        ServerLockstepGame game = ServerLockstepGame.of("b1.7.3");
        ServerLockstep runner = new ServerLockstep(game.id);
        TwinJava twin = TwinJava.resolve();
        if (!twin.isCanonical() || !JvmThroughput.enabled())
            throw new IllegalStateException("Expected the canonical game JDK and throughput flags");
        runner.useTrial(twin, classes.resolve("lockstep-agent-r8.jar"));
        ServerLockstepVariant loader = ServerLockstepVariant.load(root, game, "lazuli-loader");
        ServerLockstepKnot.prepare(root, classes, loader, game.officialJar(root));
        if (args[0].equals("prepare")) {
            System.out.println(twin.version() + " " + JvmThroughput.flags());
            return;
        }
        boolean original = switch (args[0]) {
            case "original" -> true;
            case "loader" -> false;
            default -> throw new IllegalArgumentException(args[0]);
        };
        Path trace = Path.of(args[2]).toAbsolutePath();
        String meter = System.getenv("WL_SERVER_METER");
        Process child = runner.launch(classes, original ? "official" : loader.twin(),
                Path.of(args[1]).toRealPath(), trace, Files.createDirectory(root.resolve("game")),
                List.of(), List.of(), original ? null : loader,
                meter == null ? Map.of() : Map.of("JAVA_TOOL_OPTIONS", meter));
        ServerLockstepProcesses.finish(List.of(child), List.of(trace), 0);
        if (!ServerLockstepProcesses.sha(trace).equals(HexDigest.sha256Hex(Files.readAllBytes(trace))))
            throw new IllegalStateException("The trace differs from the server report");
    }
}
