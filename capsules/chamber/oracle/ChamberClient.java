import java.io.*;
import java.nio.file.*;

/** Sample actual client-owned inventory and window slots, never the server log. */
public final class ChamberClient {
    private static OfficialClientStubs.HeadlessMinecraft client;
    private static OfficialClientOps ops;
    private static PrintWriter log;

    private static String stack(iz item) {
        return item==null ? "-" : item.c+":"+item.a+":"+item.i();
    }

    private static void observe(String phase) throws Exception {
        ops.tick(5);
        if (!(client.h.e instanceof cd)) throw new IllegalStateException("window closed");
        StringBuilder slots = new StringBuilder();
        for (int i=0; i<27; ++i) {
            if (i!=0) slots.append(',');
            slots.append(stack(client.h.e.b(i).a()));
        }
        slots.append(' ');
        for (iz item : client.h.c.a) slots.append(stack(item)).append(',');
        for (iz item : client.h.c.b) slots.append(stack(item)).append(',');
        slots.append(stack(client.h.c.i()));
        log.println(phase+" "+ops.totalTicks+" "+slots);
        if (log.checkError()) throw new IllegalStateException("observation lost");
    }

    public static void main(String[] args) throws Exception {
        WireRandom.seedMathRandom();
        client = OfficialClientStubs.createClient("WirePlayer");
        try (WireTickClient step = WireTickClient.connect(Integer.parseInt(args[0]))) {
            nb net = new nb(client,"127.0.0.1",Integer.parseInt(args[1]));
            java.lang.reflect.Field manager = nb.class.getDeclaredField("e");
            manager.setAccessible(true);
            WireNetCounter counter = WireNetCounter.attach(manager.get(net));
            step.accept(0);
            ops = new OfficialClientOps(client,net,counter,step);
            log = new PrintWriter(Files.newBufferedWriter(Paths.get("client.points")));
            net.b(new mp(client.k.b));
            ops.await("login",200,()->client.f!=null && client.h!=null && client.r==null);
            ops.await("chest",400,()->client.f.a(9,70,8)==54 && client.h.aX);
            ops.tick(5);
            client.N = true;
            client.h.c.c = 7;
            ops.tick(1);
            ops.clickBlock(1,9,70,8,1);
            ops.await("chest window",90,()->client.h.e instanceof cd && client.h.e.f!=0);
            observe("open");
            boolean deposit = "deposit".equals(args[2]);
            if (!"verify".equals(args[2])) {
                int window = client.h.e.f;
                ops.click(window,deposit?55:0,0);
                observe("cursor");
                ops.click(window,deposit?0:55,0);
                observe("settled");
            }
            observe("idle1");
            observe("idle2");
            observe("idle3");
            log.close();
            ops.input(client.h::r);
            ops.tick(3);
            ops.logout();
        }
        System.exit(0);
    }
}
