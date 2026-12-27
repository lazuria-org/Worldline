# Sourced by run.sh when WL_LOADER names a loader archive built elsewhere: the B side of each comparison runs it in
# place of the pinned one. The pinned evidence stays as it is; a view of it in the scratch folder names the other file.
#
# WL_LOADER        the loader's archive for this domain
# WL_LOADER_HAZARDS  the loader's own calls whose order or timing the driver cannot see is fixed, reviewed by its project:
#                    "class#method descriptor-and-kind<tab>reason" lines, as the agent names them when it refuses one
# WL_LOADER_HOOKS  the class the server driver fires its hook sites through (default lazuria.core.Hooks)
WL_LOADER=$(realpath "$WL_LOADER")
loader_sha=$(sha256sum "$WL_LOADER" | cut -d' ' -f1)
loader_id=lazuli-loader-$WL_DOMAIN-b1.7.3
view=$WL_PREP/view
mkdir -p "$view/local/mods/$loader_sha" "$view/loaders/mods" "$view/evidence/b1.7.3/lazuli-loader/$WL_DOMAIN-simulation"
# link every entry of a pinned folder that the view does not hold itself
show() { local e; for e in "$base/$1"/*; do [[ -e $view/$1/${e##*/} ]] || ln -s "$e" "$view/$1/"; done; }
cp "$WL_LOADER" "$view/local/mods/$loader_sha/"
sed -e "s/^expected.bytes=.*/expected.bytes=$(stat -c %s "$WL_LOADER")/" -e "s/^expected.sha256=.*/expected.sha256=$loader_sha/" \
  "$base/loaders/mods/$loader_id.properties" > "$view/loaders/mods/$loader_id.properties"
sed "s/^\(mod\.[0-9]*=$loader_id\)@.*/\1@$loader_sha/" "$base/$pin" > "$view/$pin"
grep -q "@$loader_sha\$" "$view/$pin"
if [[ -n ${WL_LOADER_HAZARDS:-} ]]; then
  n=$(grep -c '^hazard\.[0-9]*=' "$view/$pin" || true)
  while IFS=$'\t' read -r hazard reason; do
    [[ -n $hazard && $hazard != \#* ]] || continue
    [[ -n $reason ]] || { echo "$WL_LOADER_HAZARDS: no reason for $hazard" >&2; exit 2; }
    n=$((n + 1))
    printf 'hazard.%d=%s\nhazard.%d.reason=%s\n' "$n" "$hazard" "$n" "$reason" >> "$view/$pin"
  done < "$WL_LOADER_HAZARDS"
  sha256sum "$WL_LOADER_HAZARDS" >> "$WL_REPORT/hazards"
fi
show local/mods; show local; show loaders/mods; show loaders
show "evidence/b1.7.3/lazuli-loader/$WL_DOMAIN-simulation"; show evidence/b1.7.3/lazuli-loader; show evidence/b1.7.3; show evidence
for i in oracles games toolchains; do ln -s "$base/$i" "$view/$i"; done
export WL_ARCHIVE=$view
for i in local loaders evidence; do ln -sfn "$view/$i" "$i"; done
# The driver holds the hook class's name as a constant. A constant carries its own length, so another name fits.
if [[ $WL_DOMAIN == server ]]; then
  HOOKS=${WL_LOADER_HOOKS:-lazuria.core.Hooks}
  export HOOKS
  unzip -l "$WL_LOADER" "${HOOKS//.//}.class" > /dev/null || { echo "$WL_LOADER holds no $HOOKS" >&2; exit 2; }
  while read -r class; do
    perl -0777 -pi -e 'my $old = "lazuli.loader.core.Hooks"; my $o = pack("n", length $old) . $old;
      my $n = pack("n", length $ENV{HOOKS}) . $ENV{HOOKS}; s/\Q$o\E/$n/g' "$class"
  done < <(grep -rlaF lazuli.loader.core.Hooks .worldline/lockstep/classes --include='*.class')
  ! grep -rlaF lazuli.loader.core.Hooks .worldline/lockstep/classes --include='*.class' >&2 || exit 2
  grep -rqaF "$HOOKS" .worldline/lockstep/classes --include='*.class' || { echo 'the driver names no hook class' >&2; exit 2; }
fi

# A separate receipt for the loader-only arm. The original evidence is read-only.
if [[ -n ${WL_MOD:-} ]]; then
  mkdir control
  cp -a "$view/evidence" control/
  if [[ -n ${WL_MOD_HAZARDS:-} ]]; then
    n=$(grep -c '^hazard\.[0-9]*=' "$view/$pin" || true)
    while IFS=$'\t' read -r hazard reason; do
      [[ -n $hazard && $hazard != \#* ]] || continue
      [[ -n $reason && $hazard == *'#'* && $hazard != *'='* ]] || exit 2
      n=$((n + 1))
      printf 'hazard.%d=%s\nhazard.%d.reason=%s\n' "$n" "$hazard" "$n" "$reason" >> "$view/$pin"
    done < "$WL_MOD_HAZARDS"
    sha256sum "$WL_MOD_HAZARDS" >> "$WL_REPORT/hazards"
  fi
  mod_sha=$(sha256sum <"$WL_MOD" | cut -c1-64)
  mkdir -m 700 "$view/local/mods/$mod_sha"
  cp "$WL_MOD" "$view/local/mods/$mod_sha/candidate.jar"
  echo "$mod_sha  $view/local/mods/$mod_sha/candidate.jar" | sha256sum --status -c -
  [[ ! -e $view/loaders/mods/candidate.properties && ! -L $view/loaders/mods/candidate.properties ]]
  cat > "$view/loaders/mods/candidate.properties" <<EOF
id=candidate
era=b1.7.3
loader=ornithe
side=$WL_DOMAIN
expected.bytes=$(stat -c %s "$view/local/mods/$mod_sha/candidate.jar")
expected.sha256=$mod_sha
source.url=build:private paired candidate
license=private
redistributable=false
EOF
  ! grep -q '^mod\.2=' "$view/$pin" || exit 2
  printf '\nmod.2=candidate@%s\n' "$mod_sha" >> "$view/$pin"
fi
