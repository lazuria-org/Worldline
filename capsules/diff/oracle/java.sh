# Queue adapter for the existing comparator. Keep the class identity identical to direct audits.
test -d "${WORLDLINE2:-}/platform" || exit 3
main=DiffOracle
name='worldline-2 DomainTraceDiff'
mapfile -t deps < <(find "$WORLDLINE2/platform" "$WORLDLINE2/playtest" -type d -path '*/src/main/java' | LC_ALL=C sort)
sourcepath=$(IFS=:; echo "${deps[*]}")
