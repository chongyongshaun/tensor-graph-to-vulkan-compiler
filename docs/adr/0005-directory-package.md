# 0005. The artifact is an inspectable directory

- **Status:** Accepted
- **Date:** 2026-11-11
- **Supersedes:** —
- **Superseded by:** —

## Context

Compiling and running are separate phases, possibly on different machines and certainly at
different times. Something has to cross that gap, and whatever it is becomes the subject of
reproducibility: two compilations of the same graph must produce the same bytes, and a
reader must be able to explain every byte.

A single opaque blob makes reproducibility a checksum and nothing more. An inspectable
format makes it possible to diff two packages, explain a plan to a reviewer, and attach a
plan to a dissertation appendix.

## Decision

A package is a directory:

```
model.tgvcpkg/
├── manifest.json      # format version, target profile digest, file hashes, graph digest
├── plan.json          # ordered dispatch list, bindings, buffer offsets, tile parameters
├── kernels/
│   ├── 000-kernel.spv
│   └── 001-kernel.spv
└── tensors/           # optional constant inputs, when the graph embeds them
```

`plan.json` is the executable document: the runtime performs exactly the dispatches it
lists, in order, with the bindings it states. Nothing in the runtime decides anything
that is not written in the plan. A zip file is a transport wrapper (`tgvc package --zip`)
and carries no format of its own.

## Alternatives considered

| Alternative | Why it lost |
|---|---|
| One concatenated binary with a custom header | Opaque during review; every inspection needs a tool; a format bug is invisible in a diff |
| Protobuf | Adds a schema compiler to the toolchain for two documents that are written once |
| SQLite | A database for a three-file artifact; harder to review than JSON |
| Tarball with a custom member naming convention | Still a tar; the directory already is the format, the archive adds nothing |
| Zip as the canonical format | Hides the structure, complicates determinism (compression levels, timestamps) and gives no benefit until transport |

## Consequences

- Determinism has explicit rules: JSON keys sorted, numbers formatted canonically, kernels
  numbered with zero padding, no absolute paths, no timestamps, no environment data.
- The package is diffable, so a regression in scheduling shows up as a reviewable change
  in `plan.json` rather than a checksum mismatch.
- Size is larger than a packed blob; irrelevant next to a model's weights.
- A zip wrapper must reproduce the directory deterministically when asked, which means
  fixed entry order and fixed modification times.

## Reversal cost

Low to medium. The reader and writer live in one component (`docs/ARCHITECTURE.md`, execution
plan and package) and the runtime consumes the plan through a narrow interface. Replacing
the container means rewriting those two and bumping the manifest's `format_version`; no pass
or emitter is affected.

## Enforcement

`manifest.json` carries `format_version` and the hash of the plan and every kernel. The
reader rejects a package whose manifest does not match its contents — a corrupted or
hand-edited package fails at load with a diagnostic naming the mismatched entry, not at
dispatch time with a driver error.
