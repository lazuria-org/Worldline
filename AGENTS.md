# Worldline 3 engineering agreement

Read [DESIGN.md](DESIGN.md), the [guide](docs/toolchain.md) and the
[project skill](skills/worldline-c-idiomatic/SKILL.md). Run `./wl doctor` before work.
Repository files are in English. This project tests the original game with and
without changes. Preserve Worldline 2's drivers, research and recorded evidence.

## Shared documentation

Use the independent `lazuria-docs` repository for the developer guides.
Use `LAZURIA_DOCS` or default to the adjacent `../lazuria-docs` checkout.
Read `$LAZURIA_DOCS/AGENTS.md`, `$LAZURIA_DOCS/docs/worldline/overview.md`
and `$LAZURIA_DOCS/docs/playtest/project-layout.md` before changing public behavior. Update
affected guides and run `java Docs.java` there. Treat `archive/` as versioned
research. Keep local build and verification commands usable without the docs.
If that checkout is unavailable, report the documentation gap separately.

The public test interface is Playtest. Preserve `playtest.toml`,
`src/playtest/java` and `build/playtest` conventions. Use the existing
runner for spec discovery, configuration and reports. Keep native projections
optional and their reviewed data under `src/playtest/resources`.

## Ownership

- Put infrastructure in C capsules. Reusable harness, exploration and Lab changes
  belong in Capsule C. Use `./wl skills` to find c-best-practices, c-review, c-port,
  c-performance, capsule-design and echo-chamber.
- Use Java for JVM integration, game probes and proof drivers. The command layer
  lives under `capsules/chamber/oracle/native`. Keep planning, queueing and
  comparisons native. Run `bash capsules/chamber/oracle/native/parity.sh`
  with the historical fixtures to compare against the archived Java CLI.
- Keep game and loader code in their respective projects. Add a scenario as data,
  using the original game to answer it. Do not translate game methods into C or
  restore the retired simulator from another worktree. Before reusing historical
  work, review provenance and separate questions and adapters from game logic.
- Record the artifact, JDK, driver, configuration, inputs and projection behind
  each claim. Match runtime and input bytes before comparing. A candidate never
  supplies its own expected answer. Missing or unstable evidence stays unresolved.
  A production optimization must preserve reviewed behavior under its declared
  profile and show a measured gain including transfer and synchronization costs.

## Verification

Use `./wl check` for the pilot and `./wl gate` for repository changes. Exercise the
affected live suite when the official game is available. Keep existing candidate
and judge changes in separate commits. Explain changed contracts, cases or judges
in a `Judge:` trailer. Review changes to expected answers independently.
Keep JARs, assets, decompiled sources, raw traces and saves outside Git.
Preserve local work and private history. A passing gate measures behavior and
repository rules. It does not establish redistribution rights.
