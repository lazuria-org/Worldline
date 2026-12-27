#!/bin/bash
# Exercise only the exported kit from a separate, synthetic Java consumer.
set -euo pipefail
mv kit 'installed kit'
kit="$PWD/installed kit"
mkdir example
cd example
mkdir worldline
cat >Counter.java <<'EOF'
public final class Counter {
    public static int next(int count) { return Math.addExact(count, 1); }
}
EOF
cat >WorldlineProbe.java <<'EOF'
public final class WorldlineProbe implements worldline.Probe {
    public String projection() { return "counter-v1"; }
    public String observe(String input) {
        return Integer.toString(Counter.next(Integer.parseInt(input)));
    }
}
EOF
build() {
  "$JAVA_HOME/bin/javac" --release 8 -Xlint:-options -proc:none -d classes "$@"
  "$JAVA_HOME/bin/jar" cf product.jar -C classes Counter.class
}
build Counter.java
"$JAVA_HOME/bin/javac" --release 8 -Xlint:-options -cp "product.jar:$kit/probe.jar" -d adapters WorldlineProbe.java
"$JAVA_HOME/bin/jar" cf driver.jar -C adapters WorldlineProbe.class
printf 'worldline-v1\tb1.7.3\tcounter-v1\nfirst\t0\nsecond\t41\n' >worldline/moments.tsv
printf 'script %s\nfirst\t1\nsecond\t42\n' "$(sha256sum <worldline/moments.tsv | cut -c1-64)" >worldline/expected.tsv
expect() {
  local rc=0 pattern=$2
  env -i PATH=/usr/bin:/bin JAVA_HOME="$JAVA_HOME" "$kit/wl" check product.jar driver.jar >report 2>&1 || rc=$?
  if [[ $rc != "$1" ]] || ! grep -Fq "$pattern" report; then cat report; exit 2; fi
}
[[ $("$kit/wl" version) == worldline-v1 ]]
expect 0 'verdict=pass'
mv driver.jar actual-driver.jar
cp product.jar driver.jar
"$JAVA_HOME/bin/jar" uf product.jar -C adapters WorldlineProbe.class
expect 2 'probe must come from the driver jar'
mv driver.jar product.jar
mv actual-driver.jar driver.jar
sed -i 's/counter-v1/counter-v2/' worldline/moments.tsv
expect 2 'probe projection mismatch'
sed -i 's/counter-v2/counter-v1/' worldline/moments.tsv
sed -i 's/count, 1/count, 2/' Counter.java
build Counter.java
expect 1 'verdict=fail first=first'
echo >>worldline/expected.tsv
expect 2 'unexpected rows'
mv driver.jar missing
expect 2 'incomplete run'
echo 'Worldline SDK v1 passed isolated consumer, probe ownership, wrong projection, mutation and missing input checks'
