#!/bin/bash
# Private build and launch glue. The native command checks the observations.
set -euo pipefail
umask 077
out=$(realpath "$1")
src=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d "${WL_TMP:?}/mango.XXXXXXXX")
base=$(realpath "${MANGO_GAME:?set MANGO_GAME to the prepared Volume 3 .minecraft directory}")
loader=$(realpath "${LAZURIA:?set LAZURIA to a built LazuriaLoader checkout}")
libs=$(realpath "${MANGO_LIBS:?set MANGO_LIBS to the cached launcher libraries}")
build=$loader/target/loader
dist=$build/dist
deps=$loader/local/loader-deps
original=$loader/local/game/minecraft-b1.7.3-client.jar
named=$build/game/client-named.jar
game=${GAME_JDK:?}/bin/java
"$game" -version 2>&1 | grep 'version "1\.8\.'
javac -version | grep '^javac 21\.'
maps=("$deps/calamus-intermediary-gen2-b1.7.3-v2.jar" "$deps/feather-gen2-b1.7.3+build.1-v2.jar")
remap() {
  java -cp "$build/classes/core:$build/classes/spi:$build/classes/launch:$deps/*" \
    lazuria.core.mapping.RemapTool --tiny "${maps[@]}" --from "$1" --to "$2" --in "$3" --out "$4" --cp "$5"
}
cd "$work"
mkdir pack api classes boot guest
# Copy only pack inputs. Never launch a user's installation or copy saves.
(
  cd "$base"
  shopt -s nullglob
  inputs=(JarModAgent-*.jar agent Herobrine texturepacks assets bin buildcraft config coremods jarmods jarmods.list libraries millenaire mods pfaeff
          *.cfg *.props *.properties BTWConfig.txt IDResolver.txt options.txt shiftablearmor_ids.txt)
  [[ -z $(find "${inputs[@]}" -type l -print -quit) ]] || exit 2
  tar --exclude='*loader-b1.7.3-client-*.jar' --exclude='*.log' --exclude='*.lck' \
      --exclude='server.properties' -cf - -- "${inputs[@]}"
) | tar -xf - -C pack
cp "$dist/lazuria-loader-b1.7.3-client-0.1.0.jar" pack/mods/
if [[ -n ${WL_MOD:-} ]]; then
  [[ -f $WL_MOD && $WL_MOD == /*.jar && -n ${WL_MOD_WITNESS:-} && $WL_MOD_WITNESS != *$'\n'* ]] || exit 2
  [[ ! -e pack/mods/worldline-candidate.jar ]] || exit 2
  cp "$WL_MOD" pack/mods/worldline-candidate.jar
fi
printf '[host]\nmotd = "Mango"\nbroadcast = false\nunload_chunks = false\n' >pack/lazuria.toml
printf 'server-ip=127.0.0.1\nserver-port=28973\nlevel-name=world\nlevel-seed=777777\nview-distance=4\nspawn-animals=false\nspawn-monsters=false\n' >pack/server.properties
unzip -oq "$base/lazuli-jarmods.jar" 'BaseMod.class' 'ModLoader.class' 'buildcraft/api/*.class' \
  'buildcraft/transport/TilePipe*.class' 'buildcraft/core/*.class' -d api
jar cf api.jar -C api .
remap clientOfficial named "$work/api.jar" "$work/named-api.jar" "$original"
compile=(javac -Xlint:-options -proc:none --release 8)
"${compile[@]}" -cp "$named:named-api.jar" -d classes "$src/mod_RouteProbe.java"
jar cf named.jar -C classes .
"${compile[@]}" -cp "$build/classes/spi" -d ticks "$src/RouteTicks.java"
mkdir -p ticks/META-INF/services
echo worldline.routes.RouteTicks > ticks/META-INF/services/lazuria.api.Adapter
echo '{"schemaVersion":1,"id":"worldline-routes","version":"1.0.0"}' > ticks/fabric.mod.json
# The paired arms build independently. Keep the observer byte-identical.
jar --create --date=2000-01-01T00:00:00Z --file pack/mods/worldline-routes.jar -C ticks .
remap named clientOfficial "$work/named.jar" "$work/pack/mods/RouteProbe.zip" "$named"
"${compile[@]}" -cp "$build/classes/launch:$deps/fabric-loader-0.19.3.jar" -d boot "$src/RouteBoot.java"
"${compile[@]}" -cp "classes:$named:named-api.jar" -d guest "$src/RouteClient.java"
jar cf guest.jar -C guest .
remap named clientOfficial "$work/guest.jar" "$work/client.jar" "$named"
runtime=("$dist/lazuria-loader-nullgl-0.1.0.jar" "$deps/lwjgl-2.9.3.jar")
for f in "$libs"/*.jar; do [[ $f == *intermediary-upstream* ]] || runtime+=("$f"); done
runtime+=("$deps/fabric-loader-0.19.3.jar" "$deps"/asm{,-analysis,-commons,-tree,-util}-9.10.1.jar
          "$deps/sponge-mixin-0.17.3+mixin.0.8.7.jar" "${maps[0]}" "$dist/lazuria-loader-launch-0.1.0.jar")
cp=$(IFS=:; echo "${runtime[*]}")
identity() {
  sha256sum "$original" "$named" "$game" "$GAME_JDK/jre/lib/rt.jar" "$base/lazuli-jarmods.jar" \
    "${runtime[@]}" "${maps[1]}" "$src"/*.{java,json,sh} "$src/../native/routes.h" client.jar
  find pack boot -type f -print0 | sort -z | xargs -0 sha256sum
}
identity >"$out/inputs.sha256"
export ALSOFT_DRIVERS=null
trial() (
  id=$1
  home=$work/$id
  g=$home/.minecraft
  log=$out/$id.log
  mkdir "$home"
  cp -R pack "$g"
  cd "$g"
  cmd=(timeout -k 8 360 "$game" -Xmx1600m -XX:ActiveProcessorCount=4 -Djava.awt.headless=true
       -Dfabric.gameVersion=b1.7.3 -Duser.home="$home")
  if [[ $id == solo* ]]; then
    "${cmd[@]}" -Droute.solo=true -cp "$cp:$work/boot:$original" RouteBoot "$g" "$work/client.jar" >"$log" 2>&1
  else
    mkfifo "$home/in"
    exec 7<>"$home/in"
    : >"$log"
    # The interactive host screen sends mod output to console.log. Keep every route witness on stdout.
    "${cmd[@]}" -Dlazuria.host.console=raw -Dlazuria.host.port=28973 -cp "$cp:$original" lazuria.launch.Launch host --gameDir "$g" \
      <&7 >"$log" 2>&1 &
    pid=$!
    while kill -0 "$pid" 2>/dev/null; do
      if grep -Eq '^ROUTE (error|done)' "$log"; then echo stop >&7; break; fi
      sleep .25
    done
    wait "$pid"
  fi
  if [[ -n ${WL_MOD:-} ]]; then
    grep -Fxq -- "$WL_MOD_WITNESS" "$log"
  fi
  grep -Fxq 'Mod Loaded: mod_BuildCraftTransport 2.1.1' "$log"
  grep -Fxq 'Mod Loaded: mod_IC2 v1.00' "$log"
  grep '^ROUTE ' "$log" >"$out/$id.obs"
  grep -Fxq 'ROUTE done' "$out/$id.obs"
)
for i in 1 2; do
  trial "solo$i" &
  client=$!
  trial "host$i" &
  host=$!
  rc=0
  wait "$client" || rc=2
  wait "$host" || rc=2
  if ((rc)); then echo "Incomplete run. See $out/{solo,host}$i.log" >&2; exit "$rc"; fi
done
identity | cmp - "$out/inputs.sha256"
