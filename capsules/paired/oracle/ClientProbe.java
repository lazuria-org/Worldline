import java.nio.file.Files;
import java.nio.file.Path;
import java.util.concurrent.TimeUnit;

/** One fresh headless game JVM through Worldline 2's own proof drivers. */
final class ClientProbe {
    public static void main(String[] args) throws Exception {
        ClientstepWorkspace w = new ClientstepWorkspace(ClientstepGame.of("b1.7.3"));
        w.resolveTwin();
        if (Runtime.version().feature() != 21 || w.twin.isCustom() || !JvmThroughput.enabled())
            throw new IllegalStateException("Both clients require the same harness JDK 21 and flags");
        Path classes = w.out.resolve("classes");
        ClientstepVariant loader = ClientstepVariant.load(w.root, w.game.id, "lazuli-loader");
        Path agent = new ClientstepBuild(w).buildAgent(classes);
        ClientstepKnot.prepare(w, classes, loader);
        if (args[0].equals("prepare")) {
            System.out.println(Runtime.version() + " " + JvmThroughput.flags());
            return;
        }
        Path script = Path.of(args[1]).toRealPath();
        Path trace = Path.of(args[2]).toAbsolutePath();
        if (args[0].equals("original")) {
            Path live = new ClientstepTwins(w, classes).referenceVanilla(script, null);
            Files.move(live, trace);
            return;
        }
        if (!args[0].equals("loader")) throw new IllegalArgumentException(args[0]);
        Path dir = Files.createDirectory(trace.resolveSibling("game"));
        Process game = new ClientstepVariantTwins(w, classes).launchTrial(loader, agent, script, trace, dir);
        if (!game.waitFor(300, TimeUnit.SECONDS)) {
            game.destroyForcibly().waitFor();
            throw new IllegalStateException("client timed out");
        }
        String log = Files.readString(ClientstepTwins.log(trace)).replace('\\', '/');
        if (game.exitValue() != 0 || !log.contains("CLIENTSTEP_HEADLESS=awt:true,display:false,lwjgl-natives:false")
                || !log.contains("CLIENTSTEP_CLIENT_SOURCE=")
                || !log.contains(ClientstepLocalFiles.expectedClientSource(loader, w.game, dir)))
            throw new IllegalStateException("client failed or wrong source " + ClientstepTwins.tail(ClientstepTwins.log(trace)));
    }
}
