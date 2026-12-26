# Sourced by the paired launcher after staging the same pinned proof drivers.
read -r mode rounds < profile-request
read -r name key < cases
[[ $(wc -l < cases) == 1 && $jobs == 1 ]]
export WL_MODE=$mode
printf '%s %s %s %s\n' "$WL_DOMAIN" "$name" "$mode" "$rounds" > "$WL_REPORT/experiment"
identity > "$WL_REPORT/identity"
if [[ -f prefix.script ]]; then cp prefix.script "$name/$key.script"; fi
cp "$name/$key.script" "$WL_REPORT/input.script"
# Compare class bytes inside generated agent JARs without their changing ZIP timestamps.
(
  grep -vE '  .*([.]jar|/intermediary-[0-9a-f]+/[.]complete)$' "$WL_REPORT/identity"
  while read -r digest path; do
    if [[ $path == *.jar ]]; then
      content=$(unzip -p "$path" | sha256sum | cut -c1-64)
      printf '%s  %s\n' "$content" "$path"
    elif [[ $path == */intermediary-*/.complete ]]; then
      # The remapper writes the absolute path to its mapping JAR, including the scratch prefix.
      target=$(realpath -e -- "$(cat "$path")")
      [[ -f $target ]]
      content=$(sha256sum "$target" | cut -c1-64)
      printf '%s  %s\n' "$content" "$path"
    fi
  done < "$WL_REPORT/identity"
  sha256sum oracle/profile/{meter.c,meter.so,Phases.java,Span.java,marker.jar,phases.jar,collect.sh,build.sh}
  sha256sum "$WL_REPORT/profile" | cut -c1-64
  uname -srmo
) > "$WL_REPORT/runtime"
if [[ ! -f prefix.script ]]; then
  awk -v key="$name" '$1==key{print $2}' "evidence/b1.7.3/lazuli-loader/$WL_DOMAIN-simulation/traces.sha256" > "$WL_REPORT/expected"
  grep -qxE '[a-f0-9]{64}' "$WL_REPORT/expected"
else
  echo live > "$WL_REPORT/expected"
fi
printf '%s\n' "$mode" > "$WL_REPORT/mode"
for ((round=1; round<=rounds; ++round)); do
  if ((round%2)); then order=(off on); else order=(on off); fi
  for status in "${order[@]}"; do
    label=$round-$status
    mkdir "$label"
    if [[ $status == on ]]; then export WL_MEASURE="$WL_PREP/$label/data"; mkdir "$WL_MEASURE"; else unset WL_MEASURE; fi
    rc=0
    (cd "$label"; "$WL_PREP/paired" "$WL_DOMAIN" "$WL_PREP/game.sh" "$WL_PREP/$name/$key.script" > pair.json) || rc=$?
    if ((rc)); then
      cp -R "$label" "$WL_REPORT/"
      echo "invalid paired run $label" >&2
      exit "$rc"
    fi
    mkdir "$WL_REPORT/$label"
    cp "$label/pair.json" "$WL_REPORT/$label/"
    if [[ $status == on ]]; then cp -R "$label/data" "$WL_REPORT/$label/"; fi
    rm "$label"/{a1,b1,b2,a2}
    echo "$WL_DOMAIN/$name round $round $status" >&2
  done
done
identity | cmp - "$WL_REPORT/identity"
