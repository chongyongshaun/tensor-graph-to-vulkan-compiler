# 0001. Static shapes and ranked tensors only

- **Status:** Accepted
- **Date:** 2026-11-11
- **Supersedes:** —
- **Superseded by:** —

## Context

Every tensor that reaches the compiler must have a size known before the plan is written.
The arena planner allocates one buffer for the whole graph, the scheduler picks tile sizes
from the shape, and the runtime executes a plan that contains fixed byte offsets. Any of
those three breaks the moment a dimension is a runtime value: the arena becomes a
high-water mark, the tile schedule becomes a per-shape compile, and the plan stops being a
static document that can be hashed.

The frozen capability table (`docs/SCOPE.md`, `schemas/tgvc-operators-v1.json`) already
commits to this position: dimensions are positive integer literals, rank is 1 to 4, and a
tensor may not exceed 2^24 elements.

## Decision

A tensor is a ranked, statically shaped, `float32` array. Rank is between 1 and 4.
Dimensions are positive integer literals. Zero-length dimensions are rejected. The only
computed dimension in the language is the single `-1` sentinel that `Reshape` may carry,
and it is resolved during verification, not at runtime. Anything else — symbolic
dimensions, dynamic batch, unranked tensors — is rejected with `dynamic_dimension` or
`unsupported_rank`.

## Alternatives considered

| Alternative | Why it lost |
|---|---|
| Dynamic shapes with runtime bounds | Turns arena planning into a recycler, tile selection into a runtime search, and the plan into a mutable object. None of that is needed to answer RQ1–RQ3 |
| Symbolic shapes (ONNX `dim_param`) | Same cost as dynamic shapes plus a solver; the MVP has no model large enough to benefit |
| Unranked tensors with shape at execution | Every operator would need a runtime dispatch table; the verifier could not reject a malformed graph before execution |
| Fixed rank of exactly 2 | Would exclude the elementwise-vector and 3-D cases that the conformance suite uses; rank 1–4 costs nothing extra in the plan format |

## Consequences

- The arena is a single allocation with offsets computed at compile time. There is no
  allocator in the runtime (see `docs/ARCHITECTURE.md`, bufferisation component).
- The same graph compiled for a different batch size is a different package. Shape
  specialisation is a normal, acceptable cost, and it is visible in the package name.
- The verifier can reject a malformed graph before any GPU resource is created, which is
  what makes the diagnostics cheap.
- Input validation must check that supplied tensors match the declared shapes exactly;
  a mismatch is a `malformed_graph` failure at load time, not a resize.

## Reversal cost

High. Static shape information is assumed by the frontend verifier, the arena planner, the
plan format, the runtime argument binding and the package manifest. Supporting dynamic
shapes means a second planner, a bounds-checked binding path and a version bump in the
plan format. Budget it as a research extension, not a refactor.

## Enforcement

`tests/scope/scope_matrix_test.cpp` pins the policy: `ShapePolicyIsStaticRankedWithBounds`,
`DtypePolicyIsFloat32Only`, `MandatedNegativeCasesAreRejected` and
`ReshapePreservesElementCountWithOneInferredDim`. A change to the policy that is not
mirrored in the schema fails the suite.
