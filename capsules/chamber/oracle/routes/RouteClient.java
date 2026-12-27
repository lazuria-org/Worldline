import java.awt.Canvas;
import net.minecraft.client.Minecraft;
import net.minecraft.client.Session;
import net.minecraft.client.SurvivalInteractionManager;

public final class RouteClient extends Minecraft {
    private int frames;
    private RouteClient(Canvas pane) {
        super(null, pane, null, 854, 480, false);
        session = new Session("Route", "-");
    }
    @Override public void handleCrash(net.minecraft.util.crash.CrashReport report) {
        report.exception.printStackTrace();
        Runtime.getRuntime().halt(2);
    }
    @Override public void tick() {
        if (frames >= 40 && world != null) {
            if (screen != null) openScreen(null);
            paused = false;
        }
        super.tick();
        if (++frames == 40) {
            interactionManager = new SurvivalInteractionManager(this);
            startGame("world", "world", 777777L);
            openScreen(null);
        } else if (frames >= 60 && world != null && player != null) {
            if (!mod_RouteProbe.active.step(world)) {
                System.out.flush();
                Runtime.getRuntime().halt(0);
            }
        }
    }
    public static void play() throws InterruptedException {
        Canvas pane = new Canvas();
        pane.setSize(854, 480);
        Thread loop = new Thread(new RouteClient(pane), "Minecraft main thread");
        loop.start();
        loop.join();
        throw new IllegalStateException("world closed during probe");
    }
}
