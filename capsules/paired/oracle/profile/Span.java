package wl.meter;

import java.io.*;
import java.lang.management.ManagementFactory;
import java.nio.file.*;
import java.util.concurrent.atomic.AtomicBoolean;

/** Single simulation thread. Buffer measurements outside the trace, flush only on clean spans. */
public final class Span {
    private static final int LIMIT = 262144;
    private static final long[] times = new long[LIMIT], allocations = new long[LIMIT];
    private static final byte[] kinds = new byte[LIMIT];
    private static final Thread owner = Thread.currentThread();
    private static final AtomicBoolean failed = new AtomicBoolean();
    private static final com.sun.management.ThreadMXBean bean = allocationBean();
    private static int count, open = -1;
    private static long begin, allocated;
    static {
        Runtime.getRuntime().addShutdownHook(new Thread(Span::finish, "wl-phase-output"));
    }

    private static com.sun.management.ThreadMXBean allocationBean() {
        java.lang.management.ThreadMXBean b = ManagementFactory.getThreadMXBean();
        if (!(b instanceof com.sun.management.ThreadMXBean)) return null;
        com.sun.management.ThreadMXBean a = (com.sun.management.ThreadMXBean)b;
        return a.isThreadAllocatedMemorySupported() && a.isThreadAllocatedMemoryEnabled() ? a : null;
    }
    private static long bytes() {
        return bean == null ? -1 : bean.getThreadAllocatedBytes(owner.getId());
    }
    public static void start(int kind) {
        if (Thread.currentThread() != owner || open != -1) { failed.set(true); return; }
        open = kind;
        allocated = bytes();
        begin = System.nanoTime();
    }
    public static void stop(int kind) {
        long elapsed = System.nanoTime() - begin;
        if (Thread.currentThread() != owner || open != kind || count == LIMIT) { failed.set(true); return; }
        long end = bytes();
        kinds[count] = (byte)kind;
        times[count] = elapsed;
        allocations[count++] = allocated < 0 || end < allocated ? -1 : end - allocated;
        open = -1;
    }
    private static void finish() {
        if (failed.get() || open != -1 || count == 0) return;
        Path file = Paths.get(System.getenv("WL_METER"), "spans");
        try (BufferedWriter out = Files.newBufferedWriter(file, StandardOpenOption.CREATE_NEW)) {
            String[] labels = {"tick", "chunk", "frame"};
            for (int i = 0; i < count; i++)
                out.write(labels[kinds[i]] + " " + times[i] + " " + allocations[i] + "\n");
            out.write("end " + count + "\n");
        } catch (IOException e) { e.printStackTrace(); }
    }
}
