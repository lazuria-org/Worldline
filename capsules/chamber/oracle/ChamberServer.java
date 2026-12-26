import java.io.*;
import java.nio.file.*;
import net.minecraft.server.MinecraftServer;

/** Observe the game after each real server tick. Never seed anything on a restart. */
public final class ChamberServer {
    private static MinecraftServer server;
    private static PrintWriter log;
    private static int tick;

    private static String stack(fy item) {
        return item==null ? "-" : item.c+":"+item.a+":"+item.h();
    }

    private static String chest(int x) {
        gk tile = (gk)server.e[0].b(x,70,8);
        StringBuilder slots = new StringBuilder();
        for (int i=0; i<tile.a(); ++i) {
            if (i!=0) slots.append(',');
            slots.append(stack(tile.d_(i)));
        }
        return slots.toString();
    }

    private static void start(Object value, boolean first) {
        server = (MinecraftServer)value;
        if (first) {
            for (int x : new int[]{9,11}) {
                server.e[0].b(x,71,8,0,0);
                server.e[0].b(x,70,8,54,0);
            }
            ((gk)server.e[0].b(11,70,8)).a(26,new fy(1,3,0));
        }
        log.println("start "+chest(9)+" "+chest(11));
        log.flush();
        if (log.checkError()) throw new IllegalStateException("no receipt");
    }

    private static void observe() {
        ++tick;
        dl actor = server.f.i("WirePlayer");
        if (actor==null || !(actor.k instanceof bh)) return;
        StringBuilder slots = new StringBuilder();
        for (fy item : actor.i.a) slots.append(stack(item)).append(',');
        for (fy item : actor.i.b) slots.append(stack(item)).append(',');
        slots.append(stack(actor.i.j()));
        StringBuilder drops = new StringBuilder("-");
        for (dp world : server.e) {
            if (world==null) continue;
            for (Object entity : world.b) {
                if (entity instanceof ez && !((ez)entity).bh) drops.append(',').append(stack(((ez)entity).a));
            }
        }
        log.println(tick+" "+chest(9)+" "+slots+" "+chest(11)+" "+drops);
        log.flush();
        if (log.checkError()) throw new IllegalStateException("observation lost");
    }

    public static void main(String[] args) throws Exception {
        WireRandom.seedMathRandom();
        log = new PrintWriter(Files.newBufferedWriter(Paths.get("server.points")));
        WireTickServer.run("gg","c","h","g",Integer.parseInt(args[0]),
                value -> start(value,args[1].equals("deposit")), ChamberServer::observe);
    }
}
