# Evidence for the trace comparator

The [judge](../capsules/diff/judge.c) compares the complete report and the match flag. Its
[oracle](../capsules/diff/oracle/DiffOracle.java) calls Worldline 2's `DomainTraceDiff`.
This tests how we compare traces. Game behavior needs separate evidence from the official JAR.

From the repository root, set `WORLDLINE2` to the checkout containing `platform` and `playtest`
and `JAVA_HOME` to a JDK 21. Only the audit needs Java.

```sh
./capc fast capsules/diff
./capc echo capsules/diff --audit
```

Each input is the expected trace and the actual trace separated by NUL. An absent separator
means an empty actual trace. Keep empty lines and whitespace intact. For a new oracle build,
use `./capc echo capsules/diff --propose build/review` with an existing parent and a fresh
destination. Compare the proposal with both tracked files before changing the judge.

## Regression for an empty key

The original 3,500 pairs contained 3,345 distinct inputs. On a set of 12 reserved variants,
those inputs caught 11. The first four learned echoes caught no additional variant.
The survivor accepted an empty key before `=`. A directed search reduced that difference
to `t 3 =` against an empty trace. Worldline 2 reports `summary.col2`. The fifth echo
captures this case. The resulting 12/12 is a regression score on an exposed set.

Reproduce the effect of the fifth echo without editing the comparator or its evidence.

```sh
variant=$(mktemp --suffix=.c)
sed 's/if (!eq || eq == t.p)/if (!eq)/' capsules/diff/diff.c > "$variant"
./capc holdout capsules/diff "$variant"
```

The expected score is 0/1 on the baseline and 1/1 with the echoes. Use fresh variants
to estimate the next change's effect on unseen defects.
