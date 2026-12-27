import java.io.BufferedOutputStream;
import java.io.DataOutputStream;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.time.Duration;
import worldline.api.RemoteChunkSnapshot;
import worldline.b173server.B173DedicatedServer;
import worldline.b173server.B173PlayerSeed;
import worldline.b173server.B173WireClient;
import worldline.b173server.OfficialServerBootstrap;

/** Only the JVM owns the game connection. Send observed columns to the C renderer. */
public final class SeedProbe {
    private static final Duration TIMEOUT = Duration.ofSeconds(120);

    public static void main(String[] args) throws Exception {
        int port;
        try (ServerSocket socket = new ServerSocket(0, 1, InetAddress.getByName("127.0.0.1"))) {
            port = socket.getLocalPort();
        }
        long seed = Long.parseLong(args[2]);
        int radius = Integer.parseInt(args[3]);
        B173DedicatedServer server = OfficialServerBootstrap.start(
            Paths.get(args[0]), Paths.get(args[1]), port, seed, TIMEOUT);
        B173WireClient client = new B173WireClient("127.0.0.1", port, "atlas", TIMEOUT);
        try (DataOutputStream out = new DataOutputStream(new BufferedOutputStream(
                Files.newOutputStream(Paths.get(args[4]))))) {
            server.boot();
            B173PlayerSeed.write(Paths.get(args[1]), "atlas", 8.5, 120.0, 8.5);
            client.connect();
            client.synchronizePose();
            out.writeLong(seed);
            out.writeByte(radius);
            double x = 8.5, z = 8.5;
            for (int ring = 0; ring <= radius; ring++) {
                for (int cx = -ring; cx <= ring; cx++) {
                    for (int cz = -ring; cz <= ring; cz++) {
                        if (Math.max(Math.abs(cx), Math.abs(cz)) != ring) continue;
                        double tx = cx * 16 + 8, tz = cz * 16 + 8;
                        while (Math.abs(tx - x) > 4 || Math.abs(tz - z) > 4) {
                            double dx = Math.max(-4, Math.min(4, tx - x));
                            double dz = Math.max(-4, Math.min(4, tz - z));
                            client.moveAndObserve(dx, 0, dz, 1);
                            x += dx;
                            z += dz;
                        }
                        client.moveAndObserve(tx - x, 0, tz - z, 2);
                        x = tx;
                        z = tz;
                        RemoteChunkSnapshot chunk = client.awaitRemoteChunk(cx, cz).chunkAt(cx, cz);
                        out.writeByte(cx + radius);
                        out.writeByte(cz + radius);
                        for (int j = 0; j < 16; j++) {
                            for (int i = 0; i < 16; i++) {
                                for (int y = 127; y >= 0; y--) {
                                    int id = chunk.blockAt(i, y, j).legacyId();
                                    if (id < 0 || id > 255) throw new IllegalStateException("block id");
                                    out.writeByte(id);
                                }
                            }
                        }
                    }
                }
            }
        } finally {
            try { client.close(); } finally { server.close(); }
        }
    }
}
