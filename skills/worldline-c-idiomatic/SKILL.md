---
name: worldline-c-idiomatic
description: Implement, port or judge Worldline b1.7.3 C work, including lockstep observations, capability-driven mod tests and claims of behavioral fidelity.
---
# Decide from evidence

Check the game, domain, variant, script, driver and actual Java runtime before comparing.
The vanilla b1.7.3 server uses the pinned game JDK 8. Tooling may run on JDK 21. Reuse a JVM
only for stateless questions. Use independent fresh worlds for session behavior. A changed
JDK, mod set, configuration or driver invalidates a cached comparison. Require repeatable
official and mapped results to propose frozen evidence. Preserve mismatches for investigation.

One owner implements each rule. Keep version names and scenarios in data. Prefer the existing
C arena, slice and file interfaces. Verify Java numeric behavior before optimizing. Do not add
game archives, assets or decompiled sources to the repository.

For inventory, identify item kind, metadata, ownership, quantities on cursors and on the ground,
the observation tick and permitted recipe changes. A closed window and a save command alone
cannot establish restart persistence. A server view cannot establish client agreement.
For mod sets compare baseline, each mod alone and the combination under the same seed and
declared interactions. A registry hint admits a test. Only observations support its conclusion.

Start at `./wl doctor` and `./wl plan`. Inspect the sample's scope before selecting a judge.
Use `./wl check` for the pilot and `./wl gate --release` for repository certification.
Report the exact scenario, evidence, disagreements and unresolved surfaces.
