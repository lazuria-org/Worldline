import java.io.BufferedWriter;
import java.nio.file.Files;
import java.nio.file.Paths;
import worldline.extension.ExtensionAtlasPage;
import worldline.extension.ExtensionCapabilities;
import worldline.extension.ExtensionManifest;
import worldline.extension.WorldlineExtensionDiscovery;
import worldline.extension.WorldlineExtensionPlan;

/** Ask registered JVM extensions for their actual contributions. */
public final class ExtensionProbe {
    public static void main(String[] args) throws Exception {
        ExtensionCapabilities host = ExtensionCapabilities.of(
            ExtensionCapabilities.TESTKIT_V1, ExtensionCapabilities.ATLAS_V1,
            ExtensionCapabilities.CUSTOM_CONTRACT_V1);
        try (BufferedWriter out = Files.newBufferedWriter(Paths.get(args[1]))) {
            for (WorldlineExtensionPlan plan : WorldlineExtensionDiscovery.discover(Paths.get(args[0]), host)) {
                ExtensionManifest m = plan.manifest();
                for (ExtensionAtlasPage p : plan.atlasIndexPages()) {
                    String[] values = {m.id(), m.version(), m.requires().csv(), m.provides().csv(),
                        p.id(), p.title(), p.provenance(), String.join(",", p.tags()), String.join(",", p.relations())};
                    for (String value : values) {
                        if (value.contains("\t") || value.contains("\n") || value.contains("\r"))
                            throw new IllegalArgumentException("invalid extension metadata");
                    }
                    out.write(String.join("\t", values));
                    out.newLine();
                }
            }
        }
    }
}
