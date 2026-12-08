# Architecture decision records

An ADR records one decision that would otherwise be reopened every few weeks. It is
short by design: the context that forced a choice, the choice itself, what was rejected,
what it costs, and what it would take to undo. A decision with no recorded reversal cost
is not a recorded decision.

## When to write one

Write an ADR when a choice constrains more than one component, when two reasonable
engineers could disagree, or when the answer will be quoted back during review. Do not
write one for a naming preference or a formatting rule; those belong in the code and in
`.clang-format`.

## Status vocabulary

| Status | Meaning |
|---|---|
| `Proposed` | Under review; not yet binding |
| `Accepted` | Binding; the code must match it or the ADR must be superseded |
| `Superseded by NNNN` | Replaced; the old record stays for history |
| `Rejected` | Considered and declined; keeps the reasoning out of chat logs |

## The rule that makes these useful

A reversal that is not recorded is a regression. If the code stops matching an `Accepted`
ADR, one of the two is wrong and the pull request that caused the divergence has to fix
it: either revert the code or write the superseding ADR. Reviewers enforce this the same
way they enforce a failing test.

## Index

| ADR | Decision | Status |
|---|---|---|
| [0001](0001-static-shapes-and-ranked-tensors.md) | Static shapes and ranked tensors only | Accepted |
| [0002](0002-custom-mlir-dialect.md) | A custom TGVC MLIR dialect as the canonical form | Accepted |
| [0003](0003-json-first-frontend.md) | JSON is the canonical frontend; ONNX is an adapter | Accepted |
| [0004](0004-spir-v-vulkan-target.md) | SPIR-V binaries executed on Vulkan compute queues | Accepted |
| [0005](0005-directory-package.md) | The artifact is an inspectable directory | Accepted |
| [0006](0006-kernel-abi.md) | Kernel manifest and binding ABI derived from the SPIR-V module | Accepted |

## Template

```markdown
# NNNN. Title in the imperative

- **Status:** Accepted
- **Date:** YYYY-MM-DD
- **Supersedes:** —
- **Superseded by:** —

## Context
What forces the decision. Numbers where numbers exist.

## Decision
One paragraph, present tense, no hedging.

## Alternatives considered
Table of the real options and why each lost.

## Consequences
What becomes easy, what becomes expensive, what we now have to maintain.

## Reversal cost
What would have to change, and how much of the codebase it touches.

## Enforcement
Where the code or tests pin this decision down.
```
