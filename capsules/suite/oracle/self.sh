#!/bin/bash
# Exercise only the exported kit from a separate, synthetic Java consumer.
set -euo pipefail
mv kit 'installed kit'
kit="$PWD/installed kit"
cat > fixture <<'EOF'
#!/bin/sh
case $1 in
chamber) awk -v v="${MUTANT:-1}" 'BEGIN { for(i=0;i<128;i++) printf "%d\t1\t%d\t0\n",i,v }' ;;
*) awk 'BEGIN { for(i=0;i<101;i++) printf "%d\t20\t999\n",i }' ;;
esac
EOF
chmod +x fixture
"$kit/experiment" chamber ./fixture 18 >/dev/null
"$kit/experiment" lab ./fixture 18 >/dev/null
rc=0
MUTANT=2 "$kit/experiment" chamber ./fixture 18 >/dev/null 2>&1 || rc=$?
[[ $rc == 1 ]]
rc=0
"$kit/experiment" chamber /bin/true 18 >/dev/null 2>&1 || rc=$?
[[ $rc == 2 ]]
mkdir example
cd example
data=src/playtest/resources
mkdir -p "$data"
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
printf 'worldline-v1\tb1.7.3\tcounter-v1\nfirst\t0\nsecond\t41\n' >"$data/moments.tsv"
printf 'script %s\nfirst\t1\nsecond\t42\n' "$(sha256sum <"$data/moments.tsv" | cut -c1-64)" >"$data/expected.tsv"
expect() {
  local rc=0 pattern=$2
  env -i PATH=/usr/bin:/bin JAVA_HOME="$JAVA_HOME" "$kit/wl" check product.jar driver.jar >report 2>&1 || rc=$?
  if [[ $rc != "$1" ]] || ! grep -Fq "$pattern" report; then cat report; exit 2; fi
}
[[ $("$kit/wl" version) == worldline-v1 ]]
rc=0
PLAYTEST_HOME="$PWD/absent" "$kit/wl" playtest --version >report 2>&1 || rc=$?
[[ $rc == 101 ]] && grep -q PLAYTEST_HOME report || exit 2
mkdir unknown
echo invalid >unknown/worldline-test-runner-0.3.1.jar
rc=0
PLAYTEST_HOME="$PWD/unknown" "$kit/playtest" test >report 2>&1 || rc=$?
[[ $rc == 101 ]] && grep -q 'Unrecognized Playtest runner' report || exit 2
expect 0 'verdict=pass'
mv "$data" worldline
expect 2 'incomplete run'
mv src/playtest src/saved
expect 0 'Legacy v1 inputs'
mv src/saved src/playtest
mv worldline "$data"
mv driver.jar actual-driver.jar
cp product.jar driver.jar
"$JAVA_HOME/bin/jar" uf product.jar -C adapters WorldlineProbe.class
expect 2 'probe must come from the driver jar'
mv driver.jar product.jar
mv actual-driver.jar driver.jar
sed -i 's/counter-v1/counter-v2/' "$data/moments.tsv"
expect 2 'probe projection mismatch'
sed -i 's/counter-v2/counter-v1/' "$data/moments.tsv"
sed -i 's/count, 1/count, 2/' Counter.java
build Counter.java
expect 1 'verdict=fail first=first'
echo >>"$data/expected.tsv"
expect 2 'unexpected rows'
mv driver.jar missing
expect 2 'incomplete run'
echo 'Worldline SDK v1 passed isolated consumer, probe ownership, wrong projection, mutation and missing input checks'
