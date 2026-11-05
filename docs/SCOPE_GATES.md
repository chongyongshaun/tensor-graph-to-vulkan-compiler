# Scope gates

A gate is a scheduled moment where the project decides, on evidence, whether it may spend
the next block of weeks on the next milestone. Without gates, a slipping project keeps
starting new work and finishes nothing; with them, a slip is absorbed by cutting the
agreed cut line instead of by reducing quality.

Each gate maps to a milestone in the backlog. Gates are reviewed in the order they appear;
a gate that fails is a decision (cut, narrow, or re-sequence), not a delay.

## Gate model

| Gate | Milestone | The question it answers |
|---|---|---|
| G0 | M0 Proposal and architecture baseline | Is the problem, the scope and the boundary fixed? |
| G1 | M1 Engineering and IR foundation | Can a clean machine build, test and round-trip a graph? |
| G2 | M2 First Vulkan vertical slice | Does one operator run end to end and match the oracle? |
| G3 | M3 Core operator compiler | Do all seven operators run, singly and composed? |
| G4 | M4 Optimisation pipeline | Do the optimisations preserve results and change what they claim? |
| G5 | M5 Hardware-aware scheduling and memory planning | Does a target profile drive schedules that survive real bounds? |
| G6 | M6 Productised runtime and tooling | Can a packaged workload run without the compiler? |
| G7 | M7 Evaluation and final release | Do the numbers support the claims, and is everything reproducible? |
| G8 | M8 Stretch research | Is there capacity left without destabilising the release? |

## Evidence required at each gate

| Gate | Entry criteria | Evidence to produce | Exit rule |
|---|---|---|---|
| G0 | TF-001 to TF-005 complete | Proposal, scope matrix, architecture v0, ADRs 0001–0005, risk register, provenance policy | Go if all five documents exist and the scope matrix is frozen |
| G1 | TF-006 to TF-011 complete | Clean-checkout build log with the pinned toolchain; CI run with C++ and Python layers; JSON→dialect→JSON round-trip test | Go if a clean clone builds, tests and round-trips without manual steps |
| G2 | TF-012 to TF-023 complete | Package for Constant+Add; oracle comparison on deterministic and random inputs; a single command that compiles and runs it | Go if byte-identical packages reproduce and outputs match within tolerance |
| G3 | TF-024 to TF-034 complete | Conformance fixtures per operator; composed graphs; diagnostics for every rejection category | Go if all seven operators pass and every rejection names its cause |
| G4 | TF-035 to TF-045 complete | Ablation table: dispatch count, latency, memory, correctness per optimisation | Go if every optimisation either shows an effect or is reported as neutral |
| G5 | TF-046 to TF-056 complete | Target profiles for at least two devices; schedule legality checks; arena plan for a composed graph | Go if no schedule exceeds declared limits and the plan is verified |
| G6 | TF-057 to TF-067 complete | CLI compile/run/inspect/benchmark transcripts; package executed on a second machine | Go if the runtime path contains no compiler code and the CLI is reproducible |
| G7 | TF-068 to TF-082 complete | Five-metric evaluation, reproducibility instructions, dissertation draft | Go if claims are supported by measurements and the release checklist is complete |
| G8 | Only after G7 | A timeboxed extension with its own test evidence | Go only if the release remains green throughout |

## Scope-gate checklist

Run this at every gate; any unchecked item blocks the gate.

- [ ] The milestone's exit criteria are all demonstrated by an artifact, not asserted.
- [ ] The full test suite passes from a clean build directory.
- [ ] The capability matrix still matches the implementation (no operator added or dropped
      without a schema change).
- [ ] The risk register has been re-read; every critical risk has an owner and a date.
- [ ] The provenance log covers every new dependency and quoted source.
- [ ] The documentation references the released artifacts, not planned ones.
- [ ] The next milestone starts only with MUST-tier work unless a cut decision says
      otherwise.
- [ ] Any cut is recorded below, with the date and the reason.

## Cut decisions

When a gate fails, the only sanctioned responses are:

1. **Narrow** — drop work outside the frozen scope matrix (never an operator that is in it).
2. **Cut** — defer SHOULD or COULD work; record it here and in the changelog.
3. **Re-sequence** — move a task later within the same milestone, never across G7.

Cutting evidence (tests, measurements, provenance) is not a sanctioned response.

| Date | Gate | Decision | Reason | Consequence |
|---|---|---|---|---|
| — | — | — | No cuts yet | — |

## Where the gates are enforced

The machine-checkable half of each gate is automated: the dependency check
(`scripts/bootstrap.sh check`), the test suite through CTest, and the CI matrix. The human
half — review of evidence and the signed attestation — stays in this document, because a
claim about the cleanliness of a repository cannot be tested by code.
