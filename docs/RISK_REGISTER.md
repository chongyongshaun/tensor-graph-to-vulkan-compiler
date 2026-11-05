# Risk register

The register exists for one reason: at every gate the project must be able to say which
risks are still open, what they would cost, and what happens if they materialise. A risk
without a fallback is a plan that only works if nothing goes wrong.

## Scoring

Each risk is scored **likelihood × impact**, both on a 1–5 scale.

| Score | Band | Meaning |
|---|---|---|
| 15–25 | Critical | Threatens the release; needs an owner and a date at the next gate |
| 9–14 | High | Needs an active mitigation, not just awareness |
| 5–8 | Medium | Mitigation exists; review when the related component starts |
| 1–4 | Low | Accepted; monitored only |

## Register

| ID | Risk | L | I | Score | Mitigation | Trigger |
|---|---|---|---|---|---|---|
| R01 | MLIR/LLVM version drift or build cost blocks the dialect work | 3 | 4 | 12 | Pin one LLVM/MLIR commit in `deps/manifest.json`; bootstrap script refuses other versions; build MLIR once per machine | First dialect build fails, or a transitive LLVM update is needed |
| R02 | Driver variance: behaviour differs across GPUs, or no GPU is available | 3 | 3 | 9 | Target profile carries limits; validation layer on in debug; software Vulkan in CI | A dispatch passes on one device and fails on another |
| R03 | Optimisations show no measurable gain on the evaluation workload | 3 | 3 | 9 | Ablation experiments are designed before the optimiser; a null result is reported as a result | Two ablations show no dispatch-count or latency change |
| R04 | Scope creep from trying to support all of ONNX | 4 | 3 | 12 | Importer rejects everything outside the frozen matrix; conformance set fixed at M3 | A new operator request arrives without a schema change |
| R05 | Clean-room breach — employer material entering the repository | 2 | 5 | 10 | Provenance policy, review checklist, no screenshots or internal constants | Anything cannot be traced to a public source |
| R06 | Schedule compression from coursework, employment or illness | 3 | 4 | 12 | MUST tier completed before SHOULD; cut lines agreed in advance | Two consecutive gates slip by more than a week |
| R07 | Scheduler candidate search becomes unbounded | 3 | 3 | 9 | Bounded candidate set and deterministic heuristics; the naive schedule stays as baseline | Candidate enumeration exceeds the time budget at M5 |
| R08 | Non-determinism: the same graph yields different bytes or numbers | 3 | 2 | 6 | Canonical JSON, sorted package entries, seeded inputs, documented tolerance | Two compilations of one graph differ by hash |
| R09 | Package format churn invalidates fixtures and tooling | 2 | 3 | 6 | `format_version` in the manifest; one reader and one writer | A second writer appears |
| R10 | CI cannot exercise GPU paths | 4 | 3 | 12 | lavapipe/software Vulkan job; device-dependent tests marked and skipped with a reason | Required jobs cannot run the runtime tests |
| R11 | Single-maintainer capacity | 3 | 4 | 12 | Everything reproducible from a clean checkout; documentation and scripts reviewed at every gate | More than a week of no commits during term time |
| R12 | Upstream source disappears or a hash changes | 2 | 4 | 8 | `URL_HASH` pins every archive; release tarballs archived at M7 | FetchContent download fails |
| R13 | Numeric tolerance set wrongly, hiding real errors | 3 | 3 | 9 | Oracle-first comparison; tolerance derived and recorded (TF-025, TF-072) | A test passes with a visibly wrong tensor |
| R14 | Dissertation and implementation diverge | 3 | 3 | 9 | Documentation updated in the same change as the code it describes | A reviewer finds a claim the code does not support |

## Fallbacks for the critical and high risks

| Risk | If it materialises |
|---|---|
| R01 | Fall back to the JSON graph plus a project-owned IR, and keep MLIR as the dissertation's comparison point. The pipeline loses the pass infrastructure but keeps an end-to-end compiler |
| R02 | Software Vulkan (lavapipe) becomes the reference device; hardware results are reported as a separate experiment |
| R03 | Report the null result with the measurement method; the research contribution shifts from "optimisations help" to "here is how to measure whether they do" |
| R04 | The importer's reject list is the fallback: unsupported models fail early with a diagnostic instead of half-compiling |
| R05 | Stop, remove the artifact, re-derive it from a public source, and record the incident in `docs/PROVENANCE.md` |
| R06 | Cut at the agreed cut line (below), never by deleting evidence |
| R07 | Ship the naive schedule and publish the candidate analysis as a study |
| R10 | GPU tests run locally before each push; CI covers everything that does not need a device |
| R11 | The repository is the backup: scripts, gates and documents are self-sufficient |

## Cut lines

The backlog is tiered: **MUST** 75 tasks / 306 points, **SHOULD** 10 tasks / 45 points,
**COULD** 7 tasks / 56 points. Release 1.0 is the MUST tier.

| Line | Content | Rule |
|---|---|---|
| Minimum (release 1.0) | All MUST tasks: seven operators, static-shape float32, SPIR-V/Vulkan, arena planning, one meaningful fusion, evaluation on the five metrics | Never cut; slipping it is a project failure |
| Target | SHOULD tasks: extra fusion, richer inspection output, additional schedules | Cut in reverse order of dependency when R06 triggers |
| Stretch | COULD tasks and M8: experimental schedules, extra operators, extended evaluation | Only after M7 is signed off |

**Never cut, in any scenario:** the correctness evidence (oracle comparison), the
reproducibility of a package, and the provenance record. Cutting those turns a smaller
project into an unsupported claim.

## Review cadence

The register is reviewed at every gate in `docs/SCOPE_GATES.md`. A review updates the
likelihood, records the trigger events observed, and either closes a risk or adds a
mitigation with an owner and a date.
