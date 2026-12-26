/** Synthetic clock boundaries for the profiler's own tests. No game or loader required. */
public final class MeterTest {
    public static void main(String[] args) throws Exception {
        LockstepDriver.run();
        if (LockstepGame.checksum != 3) throw new AssertionError();
    }
}
final class LockstepDriver {
    static void run() throws Exception {
        LockstepGame.preload();
        LockstepGame.tickWorld();
        LockstepGame.tickTail();
        System.gc();
        Thread.sleep(230);
    }
}
final class LockstepGame {
    static volatile int checksum;
    static void tickWorld() throws Exception { Thread.sleep(20); checksum++; }
    static void preload() { checksum++; }
    static void tickTail() { checksum++; }
}
