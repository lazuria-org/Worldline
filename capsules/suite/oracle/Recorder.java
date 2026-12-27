package worldline;

import java.io.BufferedWriter;
import java.math.BigInteger;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.nio.file.StandardOpenOption;
import java.security.MessageDigest;
import java.util.Locale;

/** One fresh VM per recording. No reference answers on the probe classpath. */
public final class Recorder {
    private Recorder() {}

    public static void main(String[] args) throws Exception {
        byte[] input = Files.readAllBytes(Paths.get("moments.tsv"));
        String[] rows = new String(input, StandardCharsets.US_ASCII).split("\n", -1);
        if (rows.length < 3 || !rows[rows.length - 1].isEmpty()
                || !rows[0].startsWith("worldline-v1\tb1.7.3\t")) {
            throw new IllegalArgumentException("incomplete or unsupported moments");
        }
        byte[] digest = MessageDigest.getInstance("SHA-256").digest(input);
        Class<? extends Probe> type = Class.forName("WorldlineProbe", false, Recorder.class.getClassLoader())
                .asSubclass(Probe.class);
        if (!Files.isSameFile(Paths.get(type.getProtectionDomain().getCodeSource().getLocation().toURI()),
                Paths.get("../driver.jar"))) {
            throw new IllegalArgumentException("probe must come from the driver jar");
        }
        Probe probe = type.getConstructor().newInstance();
        if (!rows[0].equals("worldline-v1\tb1.7.3\t" + probe.projection())) {
            throw new IllegalArgumentException("probe projection mismatch");
        }
        try (BufferedWriter out = Files.newBufferedWriter(Paths.get("observed"), StandardCharsets.US_ASCII,
                StandardOpenOption.CREATE_NEW, StandardOpenOption.WRITE)) {
            out.write("worldline-trace 1\nscript ");
            out.write(String.format(Locale.ROOT, "%064x\n", new BigInteger(1, digest)));
            for (int i = 1; i < rows.length - 1; i++) {
                int tab = rows[i].indexOf('\t');
                if (tab < 1) throw new IllegalArgumentException("invalid moment at line " + (i + 1));
                String value = probe.observe(rows[i].substring(tab + 1));
                if (value == null || value.isEmpty()) throw new IllegalStateException("no observation");
                out.write(rows[i], 0, tab + 1);
                out.write(value);
                out.write('\n');
            }
            out.write("end " + (rows.length + 1) + "\n");
        }
    }
}
