import java.nio.file.Paths;
import lazuria.launch.Launch;
import net.fabricmc.api.EnvType;
import net.fabricmc.loader.impl.launch.FabricLauncherBase;
import net.fabricmc.loader.impl.launch.knot.Knot;

public final class RouteBoot {
    public static void main(String[] args) throws Exception {
        Launch.prepare(Paths.get(args[0]), false);
        ClassLoader game = new Knot(EnvType.CLIENT).init(new String[] {"--gameDir", args[0]});
        FabricLauncherBase.getLauncher().addToClassPath(Paths.get(args[1]));
        Thread.currentThread().setContextClassLoader(game);
        game.loadClass("RouteClient").getMethod("play").invoke(null);
    }
}
