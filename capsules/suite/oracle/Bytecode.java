package worldline.kit;

import java.lang.instrument.ClassFileTransformer;
import java.lang.instrument.Instrumentation;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.ProtectionDomain;
import java.util.ArrayList;
import java.util.List;
import jdk.internal.org.objectweb.asm.*;

/** JDK 21 integration for the pinned Playtest loader. Only its compilation call is
 * redirected. The runner still owns class discovery, extensions, execution and reports. */
public final class Bytecode implements ClassFileTransformer {
    private static final String LOADER = "worldline/cli/TestSpecLoader";
    private static final String SIGNATURE = "(Ljava/nio/file/Path;Ljava/util/List;)Ljava/nio/file/Path;";
    private static String compiler;

    public static void premain(String executable, Instrumentation instrumentation) {
        compiler = executable;
        instrumentation.addTransformer(new Bytecode());
    }

    @Override public byte[] transform(ClassLoader loader, String name, Class<?> type,
            ProtectionDomain domain, byte[] bytes) {
        if (!LOADER.equals(name) || loader != ClassLoader.getSystemClassLoader()) return null;
        var reader = new ClassReader(bytes);
        var writer = new ClassWriter(reader, 0);
        reader.accept(new ClassVisitor(Opcodes.ASM8, writer) {
            @Override public MethodVisitor visitMethod(int access, String name, String desc, String sig, String[] errors) {
                var method = super.visitMethod(access, name, desc, sig, errors);
                if (!name.equals("<init>")) return method;
                return new MethodVisitor(Opcodes.ASM8, method) {
                    @Override public void visitMethodInsn(int op, String owner, String name, String desc, boolean itf) {
                        if (op == Opcodes.INVOKESTATIC && owner.equals(LOADER)
                                && name.equals("compileSources") && desc.equals(SIGNATURE)) {
                            owner = "worldline/kit/Bytecode";
                        }
                        super.visitMethodInsn(op, owner, name, desc, itf);
                    }
                };
            }
        }, 0);
        return writer.toByteArray();
    }

    public static Path compileSources(Path source, List<Path> classpath) throws Exception {
        var args = new ArrayList<>(List.of(compiler, "bake", "spec", source.toString()));
        var output = Files.createTempDirectory("playtest-spec-classes-");
        args.add(output.toString());
        args.add(System.getProperty("java.class.path"));
        classpath.forEach(file -> args.add(file.toAbsolutePath().toString()));
        try {
            int code = new ProcessBuilder(args).inheritIO().start().waitFor();
            if (code != 0) throw new IllegalArgumentException("failed to compile specs from " + source);
            return output;
        } catch (Exception failure) {
            try (var files = Files.walk(output)) {
                for (Path file : files.sorted(java.util.Comparator.reverseOrder()).toList()) Files.delete(file);
            }
            throw failure;
        }
    }
}
