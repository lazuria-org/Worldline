import java.lang.instrument.ClassFileTransformer;
import java.lang.instrument.Instrumentation;
import java.security.ProtectionDomain;
import jdk.internal.org.objectweb.asm.*;

/** Add call-site clocks only to Worldline's own proof drivers. Never transform game classes. */
public final class Phases implements ClassFileTransformer {
    public static void premain(String unused, Instrumentation instrument) {
        instrument.addTransformer(new Phases());
    }

    public byte[] transform(ClassLoader loader, String name, Class<?> type, ProtectionDomain domain, byte[] bytes) {
        if (name == null) return null;
        String shortName = name.substring(name.lastIndexOf('/') + 1);
        boolean server = shortName.equals("LockstepDriver");
        if (!server && !shortName.equals("ClientstepMain")) return null;
        ClassReader input = new ClassReader(bytes);
        ClassWriter out = new ClassWriter(input, ClassWriter.COMPUTE_MAXS);
        input.accept(new ClassVisitor(Opcodes.ASM5, out) {
            public MethodVisitor visitMethod(int access, String method, String desc, String sig, String[] errors) {
                MethodVisitor next = super.visitMethod(access, method, desc, sig, errors);
                if (!method.equals("run") && !(server && method.equals("preload"))) return next;
                return new MethodVisitor(Opcodes.ASM5, next) {
                    private void mark(String event, int kind) {
                        super.visitInsn(Opcodes.ICONST_0 + kind);
                        super.visitMethodInsn(Opcodes.INVOKESTATIC, "wl/meter/Span", event, "(I)V", false);
                    }
                    public void visitMethodInsn(int op, String owner, String call, String signature, boolean itf) {
                        String at = owner.substring(owner.lastIndexOf('/') + 1) + "." + call;
                        if (server && at.equals("LockstepGame.tickWorld")) mark("start", 0);
                        if (server && at.equals("LockstepGame.preload")) mark("start", 1);
                        if (!server && at.equals("ClientstepClock.advance")) mark("start", 0);
                        if (!server && at.equals("ClientstepMain.frameEnd")) mark("start", 2);
                        super.visitMethodInsn(op, owner, call, signature, itf);
                        if (server && at.equals("LockstepGame.tickTail")) mark("stop", 0);
                        if (server && at.equals("LockstepGame.preload")) mark("stop", 1);
                        if (!server && at.equals("ClientstepLoaderHooks.afterTick")) mark("stop", 0);
                        if (!server && at.equals("ClientstepFrame.rest")) mark("stop", 2);
                    }
                };
            }
        }, 0);
        return out.toByteArray();
    }
}
