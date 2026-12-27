# Optional JDK integration check. No game or W2 files needed.
bash "$here/build.sh" "$here"
mkdir mock
mkdir mock-src
cp "$here/MeterTest.java" mock-src/
"$WL_SOURCE/wl" playtest bake game mock-src mock
for jdk in "$GAME_JDK" "$JAVA_HOME"; do
  for model in observe lab; do
    dest=$(mktemp -d "$WL_TMP/mock-XXXXXX")
    flags=("-agentpath:$here/meter.so=$model")
    if [[ $model == lab ]]; then
      if [[ $jdk == "$JAVA_HOME" ]]; then flags+=(--add-exports=java.base/jdk.internal.org.objectweb.asm=ALL-UNNAMED); fi
      flags+=("-javaagent:$here/phases.jar")
    fi
    WL_METER="$dest" "$jdk/bin/java" "${flags[@]}" -cp mock MeterTest
    grep -qx "mode $model" "$dest/vm"
    grep -qE '^samples [1-9]' "$dest/vm"
    grep -qE '^gc [1-9]' "$dest/vm"
    [[ $(tail -n1 "$dest/vm") == end ]]
    if [[ $model == lab ]]; then
      grep -q '^chunk ' "$dest/spans"
      grep -q '^tick ' "$dest/spans"
      grep -qx 'end 2' "$dest/spans"
    else
      [[ ! -e $dest/spans ]]
    fi
    echo "+ $model probe $jdk"
  done
done
