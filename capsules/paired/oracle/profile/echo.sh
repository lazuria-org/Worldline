# Typed temporal prefix search. Require a budget breach on every repetition of the same tick.
validate_axis() {
  side "$1"
  [[ $2 =~ ^[1-9][0-9]{0,10}$ && $3 =~ ^[1-9][0-9]{0,5}$ ]] || die "budget in us and first tick must be positive"
}
breach() {
  local col=2
  if [[ $2 == loader ]]; then col=4; fi
  awk -v col="$col" -v us="$3" -v start="$4" '$1>=start && $col>us*1000 {print $1; exit}' "$1/ticks.tsv"
}
repeat() {
  local col=2
  if [[ $2 == loader ]]; then col=4; fi
  awk -v col="$col" -v us="$3" -v tick="$4" '
    $1==tick {
      if ($col>us*1000) print "fail"
      else if ($(col+1)<=us*1000) print "pass"
      else print "unresolved"
    }' "$1/ticks.tsv"
}
explore() {
  local root=$1 who=$2 us=$3 dst=$4 start=$5 tick domain name mode rounds
  validate_axis "$who" "$us" "$start"
  verify "$root"
  read -r domain name mode rounds < "$root/experiment"
  [[ $mode == lab && $rounds -ge 2 ]] || die "need at least two Lab rounds"
  tick=$(breach "$root" "$who" "$us" "$start")
  [[ -n $tick ]] || die "no repeated breach on the scanned ticks"
  mkdir -m 700 -- "$dst"
  clang -O2 -std=gnu11 -Wall -Wextra -Werror "$here/report.c" -o "$WL_TMP/prefix"
  (cd "$root"; "$WL_TMP/prefix" "$tick") > "$WL_TMP/prefix.script"
  collect lab "$domain" "$dst/trial" "$name" "$rounds"
  cmp -s "$root/runtime" "$dst/trial/runtime" || die "runtime changed during reduction"
  [[ $(repeat "$dst/trial" "$who" "$us" "$tick") == fail ]] || die "shorter prefix did not reproduce reliably"
  cp "$root/receipt" "$dst/source.receipt"
  echo "$who $us $tick $start" > "$dst/rule"
  (cd "$dst"; sha256sum rule source.receipt trial/receipt > moment)
  printf '{"status":"proposed","side":"%s","budget_us":%s,"tick":%s,"first_tick":%s}\n' "$who" "$us" "$tick" "$start"
}
replay() {
  local src=$1 dst=$2 who us tick start domain name mode rounds result
  verify "$src/trial"
  (cd "$src"; sha256sum rule source.receipt trial/receipt | cmp -s - moment) || die "changed moment"
  read -r who us tick start < "$src/rule"
  validate_axis "$who" "$us" "$tick"
  read -r domain name mode rounds < "$src/trial/experiment"
  cp "$src/trial/input.script" "$WL_TMP/prefix.script"
  collect lab "$domain" "$dst" "$name" "$rounds"
  for file in runtime input.script experiment trace; do
    cmp -s "$src/trial/$file" "$dst/$file" || die "changed $file"
  done
  result=$(repeat "$dst" "$who" "$us" "$tick")
  printf '{"verdict":"%s","side":"%s","budget_us":%s,"tick":%s}\n' "$result" "$who" "$us" "$tick"
  case $result in pass) exit 0 ;; fail) exit 1 ;; *) exit 2 ;; esac
}

# Scan an explicit case list in the supplied order. Each case gets a new disposable launcher.
search() {
  local domain=$1 who=$2 us=$3 dst=$5 start=$6 name trial
  validate_axis "$who" "$us" "$start"
  [[ $domain == server || $domain == client ]] || die domain
  shift 6
  for name in "$@"; do
    [[ $name =~ ^[a-z0-9-]+$ ]] && awk -v n="$name" '$1==n {seen++} END {exit seen!=1}' "$here/../$domain.tsv" || die "unknown case $name"
  done
  mkdir -m 700 -- "$dst"
  printf '%s\n' "$@" > "$dst/plan"
  for name in "$@"; do
    trial=$dst/$name
    sh "$WL_ROOT/wl" profile lab "$domain" --live "$trial" "$name" 2 >/dev/null
    verify "$trial"
    if [[ -n $(breach "$trial" "$who" "$us" "$start") ]]; then
      explore "$trial" "$who" "$us" "$dst/moment" "$start"
      return
    fi
  done
  die "no repeatable spike in the selected cases"
}
