package worldline.routes;

import java.lang.reflect.Method;
import lazuria.api.Adapter;
import lazuria.api.AdapterContext;
import lazuria.api.Archive;
import lazuria.api.Claim;
import lazuria.api.Environment;
import lazuria.api.Lifecycle;

/** Observe the host after every world tick, even when a frame spans several ticks. */
public final class RouteTicks implements Adapter {
    private Method step;
    private boolean done;

    public String id() { return "worldline-routes"; }
    public int priority() { return 0; }
    public Claim classify(Archive archive, Environment env) { return Claim.none(); }

    public void configure(AdapterContext context) {
        if (!Boolean.getBoolean("route.solo"))
            context.events().on(Lifecycle.CLIENT_TICK, -1000, event -> tick(event.arg(0)));
    }

    private void tick(Object client) {
        if (done) return;
        try {
            if (step == null) {
                ClassLoader game = client.getClass().getClassLoader();
                step = game.loadClass("mod_RouteProbe").getMethod("hostTick", Object.class);
            }
            done = !(Boolean)step.invoke(null, client);
        } catch (ReflectiveOperationException e) {
            throw new IllegalStateException("host route probe unavailable", e);
        }
    }
}
