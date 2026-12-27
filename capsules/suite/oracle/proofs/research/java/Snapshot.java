import java.nio.file.Path;
import worldline.atlas.AtlasStore;
class Snapshot {
    public static void main(String[] args) {
        System.out.print(AtlasStore.standard(Path.of(".")).canonical());
    }
}
