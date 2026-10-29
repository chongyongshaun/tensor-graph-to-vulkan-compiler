# 0002. A custom TGVC MLIR dialect as the canonical form

- **Status:** Accepted
- **Date:** 2026-11-11
- **Supersedes:** —
- **Superseded by:** —

## Context

The compiler needs one in-memory representation that the verifier, the optimiser, the
scheduler and the emitter all agree on. Three candidates exist: keep the JSON graph as the
only representation and walk it in every pass, lower immediately into upstream MLIR
dialects (`arith`, `linalg`, `tensor`), or define a small project dialect and lower out of
it once.

Walking JSON in every pass means every pass re-implements shape checks, every pass is
hard to test in isolation, and there is no textual form to put in a golden test. Lowering
straight into upstream dialects means the seven MVP operators acquire the semantics of
whatever upstream op they were mapped to, which is how compiler projects lose control of
their own diagnostics.

The project already depends on MLIR being buildable (pinned in `deps/manifest.json`), and
the architecture document names the TGVC dialect as the canonical L1.

## Decision

Define a small MLIR dialect, `tgvc`, with one operation per MVP operator plus a ranked
static tensor type. The canonical pipeline is:

1. JSON graph → `tgvc` operations in a `func.func` (L1).
2. Verified `tgvc` form → optimised `tgvc` form (canonicalisation, folding, fusion).
3. Optimised `tgvc` form → staged, tiled and bufferised form.
4. That form → SPIR-V.

Upstream dialects (`arith`, `func`, and later `gpu`/`spirv`) appear only after step 3.
The dialect owns its verifiers, and every rejection the frontend can produce has a
matching verifier diagnostic.

## Alternatives considered

| Alternative | Why it lost |
|---|---|
| JSON as the only IR | No textual golden tests, no pass infrastructure, shape logic duplicated in every pass, no SSA |
| Lower to `linalg`/`tensor` immediately | Inherits upstream semantics and diagnostics; the MVP's rejection taxonomy would have to be translated back out of upstream errors |
| Adopt TOSA or StableHLO as the canonical form | Both are large, both are versioned independently of the project, and neither describes the scheduler or memory decisions this project is researching |
| A Python IR | The passes are C++ and the emitters need the MLIR infrastructure anyway |

## Consequences

- Every MVP operator needs a TableGen definition, a verifier and a canonicaliser; that is
  roughly a day of work per operator and it is the bulk of the dialect epic (TF-E03).
- Passes become testable as transformations on text (`mlir-opt`-style), which is what the
  lit harness in `tests/lit` exists for.
- The project takes a hard dependency on a specific MLIR version. That version is pinned in
  `deps/manifest.json` and is the reason TF-007 exists before the dialect work starts.
- The dialect is deliberately not a general tensor language: adding an operator requires a
  schema change in `schemas/tgvc-operators-v1.json` first.

## Reversal cost

High. The dialect is the pivot of the pipeline: the frontend lowers into it, the optimiser
rewrites it, the scheduler annotates it, and the emitter consumes it. Replacing it means
replacing four components and rewriting the lit suite. This is the single most expensive
decision in the set, which is exactly why it is written down.

## Enforcement

The dialect lands with TF-012 (skeleton) and TF-013/TF-014 (operators). The lit suite in
`tests/lit` is the enforcement mechanism: verifier rejections and canonicalisation results
are golden files, so a dialect change that alters semantics shows up as a diff.
