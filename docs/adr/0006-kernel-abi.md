# 0006. Kernel manifest and binding ABI derived from the SPIR-V module

- **Status:** Accepted
- **Date:** 2026-12-08
- **Supersedes:** —
- **Superseded by:** —

## Context

The runtime will load a SPIR-V binary and bind buffers to descriptor set 0. It must know
which binding holds which tensor, how many elements each buffer has, the entry point, the
workgroup size, and how many workgroups to dispatch. Those facts exist in the SPIR-V
module (bindings, set numbers, types, entry point, LocalSize), but Vulkan does not hand
them to the application in a useful form, and deriving them by hand for a second binary is
how a runtime and a compiler drift apart.

The manifest is the one file both compiler and runtime read. It has to be deterministic,
so two compiles of the same graph produce identical bytes, and it has to be validated at
read time, so a hand-edited or truncated manifest is rejected instead of trusted.

## Decision

One JSON manifest per SPIR-V module, named in the package (the runtime reads it by
convention from the package directory). It is derived from the compiled SPIR-V module, not
written by hand: the entry point, the LocalSize execution mode, and every StorageBuffer
global variable with its binding, descriptor set, array length and element size are read
from the `spirv.module` after lowering.

Field order is fixed and buffers are sorted by `(descriptor_set, binding)`, so the output
is byte-identical for identical inputs. The compiler validates the manifest it is about
to write; the runtime validates the manifest it is about to read. The validator is the
same code in both cases: schema version `1.0.0`, three-element workgroup sizes, a workgroup
count that covers the element count, at least two buffers with unique descriptor
bindings, exactly one output, and `size_bytes == element_count * 4` for float32.

`TF-020` names the ABI as the contract between `tgvc-opt` and the runtime; `TF-022` is
the first consumer.

## Alternatives considered

| Alternative | Why rejected |
|---|---|
| Hard-code the binding layout in the runtime | The runtime becomes coupled to one code generator version; a change in lowering breaks it silently |
| Reflect the SPIR-V at load time | Requires a reflection library or a second parser; the compiler already has the module in memory and can write the facts once, deterministically |
| Hand-write the manifest in the package | Drifts from the binary; no single source of truth for the test |
| Embed the manifest inside the SPIR-V module as debug info | Vulkan implementations strip unknown non-semantic debug info in some drivers; a separate JSON file is inspectable and diffable |

## Consequences

- The runtime has no reflection dependency and no compiler dependency.
- A manifest is diffable in a review and a golden file in the test suite.
- Adding a new kernel feature (push constants, storage image) requires extending the
  schema in `schemas/kernel-manifest-v1.json`, the writer, the validator and the golden
  test together.
- The element count is pinned to the graph's static shapes, which is already a project
  assumption (ADR 0001).

## Reversal cost

Moderate. The manifest is produced by `deriveKernelManifest` in
`lib/Conversion/ToSpirv.cpp` and consumed by `lib/Vulkan/Runtime.cpp`; both would change,
the schema file would change, and the golden test would be regenerated. Nothing in the
SPIR-V output itself changes.

## Enforcement

- `tests/conversion/manifest_test.cpp`: derivation from a compiled module, deterministic
  canonical text, every validation rule, and the golden file
  `tests/golden/add_2x2_manifest.golden`.
- `tests/conversion/check_manifest.cmake`: the CLI path emits a manifest with the
  required fields.
- `schemas/kernel-manifest-v1.json`: the schema the validator and the tests target.
