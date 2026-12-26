import java.io.*;
import java.lang.reflect.*;
import java.nio.*;
import java.nio.file.*;
import java.util.*;
import jdk.internal.org.objectweb.asm.*;

/** The official Beta 1.7.3 server's own World over nine chunks, played as a situation says. The JAR is not changed on disk: as its
 *  classes load, every generator the game leaves to the clock gets a seed, as the lockstep traces do. The grammar of a
 *  situation is in capsules/play/capsule.h. */
public final class Tank {
  public static void main(String[] a) throws Exception {
    PrintStream quiet = System.out;
    System.setOut(System.err); // the game talks while it loads
    java.util.jar.JarFile jar = new java.util.jar.JarFile(a[1]);
    Method answer = null;
    try (DataInputStream in = new DataInputStream(new BufferedInputStream(Files.newInputStream(Paths.get(a[3]))));
        DataOutputStream out = new DataOutputStream(new BufferedOutputStream(Files.newOutputStream(Paths.get(a[4]))))) {
      write(out, a[5].getBytes("UTF-8"));
      while (in.available() > 0) {
        byte[] s = new byte[Integer.reverseBytes(in.readInt())];
        in.readFully(s);
        if (answer == null) answer = new Loader(Paths.get(a[0]), jar).loadClass("TankWorld").getMethod("answer", String.class, byte[].class);
        byte[] said = (byte[]) answer.invoke(null, a[2], s);
        write(out, said);
        if (said[said.length - 2] == '!') answer = null; // the game broke off half way: its classes may remember it
      }
    }
    quiet.flush();
  }

  static void write(DataOutputStream out, byte[] b) throws IOException {
    out.writeInt(Integer.reverseBytes(b.length));
    out.write(b);
  }

  static final class Loader extends ClassLoader {
    final Path own;
    final java.util.jar.JarFile jar;
    Loader(Path own, java.util.jar.JarFile jar) { super(ClassLoader.getSystemClassLoader().getParent()); this.own = own; this.jar = jar; }

    @Override public InputStream getResourceAsStream(String name) {
      try { return jar.getInputStream(jar.getJarEntry(name)); } catch (IOException e) { throw new UncheckedIOException(e); }
    }

    @Override protected Class<?> findClass(String name) throws ClassNotFoundException {
      try {
        Path mine = own.resolve(name + ".class");
        if (Files.exists(mine)) { byte[] b = Files.readAllBytes(mine); return defineClass(name, b, 0, b.length); }
        java.util.jar.JarEntry e = jar.getJarEntry(name.replace('.', '/') + ".class");
        if (e == null) throw new ClassNotFoundException(name);
        ByteArrayOutputStream all = new ByteArrayOutputStream();
        try (InputStream in = jar.getInputStream(e)) { byte[] part = new byte[8192]; for (int n; (n = in.read(part)) > 0;) all.write(part, 0, n); }
        byte[] b = seeded(all.toByteArray());
        return defineClass(name, b, 0, b.length);
      } catch (IOException e) { throw new ClassNotFoundException(name, e); }
    }

    /** `new Random()` becomes `new Random(TankWorld.seed(class))`. */
    static byte[] seeded(byte[] b) {
      ClassReader r = new ClassReader(b);
      ClassWriter w = new ClassWriter(r, ClassWriter.COMPUTE_MAXS);
      final String owner = r.getClassName();
      r.accept(new ClassVisitor(Opcodes.ASM5, w) {
        @Override public MethodVisitor visitMethod(int access, String n, String d, String s, String[] x) {
          return new MethodVisitor(Opcodes.ASM5, super.visitMethod(access, n, d, s, x)) {
            @Override public void visitMethodInsn(int op, String of, String name, String desc, boolean itf) {
              if (op == Opcodes.INVOKESPECIAL && of.equals("java/util/Random") && name.equals("<init>") && desc.equals("()V")) {
                visitLdcInsn(owner);
                super.visitMethodInsn(Opcodes.INVOKESTATIC, "TankWorld", "seed", "(Ljava/lang/String;)J", false);
                super.visitMethodInsn(op, of, name, "(J)V", false);
              } else super.visitMethodInsn(op, of, name, desc, itf);
            }
          };
        }
      }, 0);
      return w.toByteArray();
    }
  }
}
