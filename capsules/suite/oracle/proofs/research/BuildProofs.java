import java.util.*;
import java.nio.file.*;
public final class BuildProofs {
  public static void main(String[] args) throws Exception {
    Path root=Path.of("").toRealPath();
    Path build=root.resolve(".worldline/build");
    Files.createDirectories(build);
    Properties cfg=new Properties();
    try(var input=Files.newInputStream(root.resolve("gate/architecture/layers.properties"))){cfg.load(input);}
    new ModuleBuild(root, build, cfg, List.of(cfg.getProperty("modules").split(","))).compileAll();
    new PortableAdapterCheck(root,build,"8").execute();
  }
}
