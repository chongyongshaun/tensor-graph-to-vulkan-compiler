# Dissertation material: background and related work

This directory holds the draft background chapter for the dissertation (TF-082). It is a
writing draft kept in the repository so that every claim can be checked against the code and
the cited public source as the project evolves.

- [background.md](background.md) — background chapter draft: tensor graphs, MLIR, SPIR-V and
  Vulkan, and the shaping of the evaluation.
- [related-work.md](related-work.md) — comparison table positioning TGVC against MLIR
  tutorials, general machine-learning compilers, and production inference frameworks.
- [claim-ledger.md](claim-ledger.md) — every borrowed claim with its source, plus the
  provenance statement.

## Ground rules

- Only public specifications, papers, and open-source documentation are cited. No proprietary
  or vendor-confidential material is used, in particular no proprietary Arm material.
- Claims about other systems are limited to what their public documentation states, and are
  hedged where documentation was not read directly for a detail.
- The contribution is stated narrowly: a bounded, reproducible static-shape compiler and its
  differential evaluation, not a general-purpose or superior production compiler.
