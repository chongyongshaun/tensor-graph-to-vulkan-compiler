# Provenance and clean-room policy

This project sits next to the author's employment domain. The rule that follows from that
is simple and absolute: **nothing in this repository may originate from, or be derived
from, non-public employer material.** Not code, not headers, not internal formats, not
constants, not screenshots, not device codenames, not performance numbers, not issue text.

Everything here must be reconstructable from public documentation and the author's own
work. This document is the evidence that it is.

## Definitions

| Term | Meaning |
|---|---|
| **Public source** | Material published under a licence that permits use: specifications, open-source repositories, papers, textbooks |
| **Internal material** | Anything not publicly published by the employer: source, headers, internal docs, e-mails, tickets, dashboards, device names, unreleased measurements |
| **Derived** | Written by the author but based on internal material — reimplementations, summaries, parameter tables read off an internal tool |
| **Project material** | Original work produced for this project, with no internal input |

Derived material counts as internal material. Rewriting it in different words does not
launder it.

## Hard rules

1. No internal material is copied, paraphrased, screenshotted, or quoted, in any file of
   this repository, including commit messages, issues, and comments.
2. No internal identifiers: product names, device codenames, internal configuration keys,
   file-format names, internal ticket identifiers.
3. No internal measurements. Every number in this repository is either produced by this
   project's own harness or cited from a public source with a link.
4. No code adapted from a public source without its licence being compatible and recorded
   in the provenance log below.
5. When in doubt, the artifact does not enter. Re-derive it from a public specification or
   leave the feature out.

## Allowed public sources

| Kind | Examples | Licence expectation |
|---|---|---|
| API specifications | Vulkan specification, SPIR-V specification, ONNX operator set | Khronos / Apache-2.0 style; normative text may be cited with attribution |
| Compiler infrastructure | LLVM/MLIR documentation and source | Apache-2.0 with LLVM exception |
| Libraries | googletest, nlohmann/json | BSD-3-Clause, MIT |
| Papers and textbooks | GPU architecture, compiler optimisation | Cite; no code copied |
| Standard algorithms | Tiling, liveness analysis, constant folding | Public domain knowledge; implementation is original |

A dependency whose licence is copyleft (GPL, AGPL) is not accepted without a written
decision recorded as an ADR, because it would constrain how the project can be published.

## Procedure for any third-party artifact

1. Identify the exact source (URL, tag or commit).
2. Record it in the provenance log with its licence.
3. Check the licence against the policy above.
4. Confirm the artifact has no internal origin.
5. Add the entry to `deps/manifest.json` if it is a build or runtime dependency, or to the
   log only if it is documentation.

## Provenance log

| Artifact | Source | Licence | Use |
|---|---|---|---|
| googletest 1.15.2 | https://github.com/google/googletest | BSD-3-Clause | C++ test framework, fetched at configure time by SHA-256 |
| nlohmann/json 3.11.3 | https://github.com/nlohmann/json | MIT | JSON parsing for schemas and fixtures |
| Vulkan specification | https://registry.khronos.org/vulkan/ | Khronos licence | API behaviour and limits, cited in ADR 0004 |
| SPIR-V specification | https://registry.khronos.org/SPIR-V/ | Khronos licence | Instruction set and validation environment |
| ONNX operator documentation | https://onnx.ai/onnx/operators/ | Apache-2.0 | Semantics for the imported subset (M3) |
| MLIR documentation | https://mlir.llvm.org/ | Apache-2.0 (LLVM exception) | Dialect and pass infrastructure (planned, R01) |

## Review checklist

Applied to every pull request that adds or changes a file containing more than original
prose or original code:

- [ ] Every quoted or adapted fragment has a log entry above.
- [ ] No identifier in the change appears in internal material.
- [ ] Every number is produced by this project's harness or cites a public source.
- [ ] The licence of any new dependency is listed and compatible.
- [ ] New dependencies are recorded in `deps/manifest.json`.

## Incident response

If internal material is found in the repository or in its history:

1. Stop merging.
2. Remove the artifact from the working tree.
3. Record the incident here with the date and the artifact's origin (without reproducing
   the content).
4. Rewrite history if the artifact was committed.
5. Re-derive whatever was genuinely needed from a public source.

## Attestation

At each release gate the author signs the statement below in the release checklist:

> I confirm that every artifact in this repository is original work or is derived from a
> public source recorded in the provenance log, and that no non-public employer material
> has entered the repository at any point.
