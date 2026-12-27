#!/usr/bin/env bash
# The diagnostic server only runs in the qualification driver's temporary sandbox.
set -euo pipefail
mapped=$WL_RUNTIME/inputs/workspaces/b1.7.3/minecraft_server/bin
options=()
if [[ $WL_ARM == candidate ]]; then
    dir=$WORLDLINE_SENSITIVITY_DIR
    options=(--add-exports java.base/jdk.internal.org.objectweb.asm=ALL-UNNAMED
             --add-exports java.base/jdk.internal.org.objectweb.asm.tree=ALL-UNNAMED
             "-Dsensitivity.mapped=$mapped" "-Xbootclasspath/a:$dir/hooks.jar"
             "-javaagent:$dir/lockstep-agent.jar=sensitivity:$WORLDLINE_SENSITIVITY_MUTANT")
    exec > >(tee "$dir/candidate/agent.log") 2>&1
fi
exec "$JAVA_HOME/bin/java" -Xmx1g -Djava.awt.headless=true "${options[@]}" \
    -cp "$mapped:$WORLDLINE_SENSITIVITY_DIR/resources" net.minecraft.server.MinecraftServer nogui
