# GPU code generation

`tgvc` lowers a verified elementwise kernel to a SPIR-V compute module and serialises
it to a binary. This is the second half of the compile pipeline: the dialect and
inference live in [DIALECT.md](DIALECT.md), the shape of the whole compiler is in
[ARCHITECTURE.md](ARCHITECTURE.md).

## What is lowered

The pass `tgvc-lower-to-spirv` takes a module produced by `tgvc-lower-to-linalg` and
turns each `linalg.generic` kernel whose body is elementwise into a SPIR-V module.
It recognises the arithmetic of the frozen schema: `arith.addf`, `arith.mulf`, and the
`arith.maxnumf` pattern described by `ReLU`.

## Shape of the emitted module

| Aspect | Decision |
|---|---|
| Version | SPIR-V 1.3, capabilities `Shader`, extension `SPV_KHR_storage_buffer_storage_class` |
| Entry point | `GLCompute`, named `main`, with `LocalSize` 64 × 1 × 1 |
| Guard | `spirv.mlir.selection` around the body: `id.x < elementCount` |
| Buffers | one `StorageBuffer` `Block` struct per input, then the output; descriptor set 0, bindings in operand order |
| Element addressing | `AccessChain` with `[0, id.x]`, array stride 4 bytes, member offset 0 |
| Workgroup size | fixed 64 threads, the smallest safe configuration for all shapes in the matrix |
| ReLU | ordered `FOrdGreaterThan` against 0.0 followed by `Select` |

The workgroup is deliberately not tuned yet: scheduling and tiling belong to the
hardware-aware slice. One thread per element with a bounds guard is correct for any
element count, and the pass rejects counts above the signed 32-bit index limit rather
than emitting an invalid SPIR-V module.

## What the pass refuses

Errors are emitted as `lower-to-spirv: ...` on the operation that caused them, and the
driver exits non-zero:

| Rejection | Meaning |
|---|---|
| no elementwise kernel found | the module has no lowered `linalg.generic` to convert |
| kernel must have exactly one result | multi-result kernels are not part of the schema |
| kernel result must be a static ranked tensor | something other than a shaped float tensor reached the pass |
| kernel inputs must have the result's shape and type | operand mismatch after lowering |
| unsupported operation inside the kernel | arithmetic outside the lowered set |
| relu requires one operand to be the zero constant | the `maxnumf` pattern does not match ReLU |
| count > int32 maximum | the shape cannot be indexed in SPIR-V 32-bit integers |

## Serialisation

`tgvc::serializeSpirvModule` finds the single `spirv.module` in the MLIR module and
returns the `uint32_t` word stream from MLIR's SPIR-V serialiser. The driver writes it
when `--emit-spirv <file>` is given. The golden file
`tests/golden/add_2x2_spv.golden` pins the bytes of the `add_2x2` fixture and is
regenerated only with `scripts/update_goldens.sh`.

The emitted binary validates with `spirv-val --target-env spv1.3` and
`--target-env vulkan1.1`. The CTest suite runs `spirv-val` automatically when the tool
is on `PATH`.

## Using it

```sh
tgvc-opt --import-json tests/fixtures/add_2x2.json --lower-to-linalg --lower-to-spirv
tgvc-opt --import-json tests/fixtures/add_2x2.json --lower-to-linalg --lower-to-spirv \
         --emit-spirv build/add_2x2.spv
```

The first prints the lowered module, with the `func.func` replaced by the
`spirv.module`. The second writes the binary that the runtime package will carry.

## The kernel manifest

`--emit-manifest <file>` writes the binding contract beside the binary:

```sh
tgvc-opt --import-json tests/fixtures/add_2x2.json \
         --lower-to-linalg --lower-to-spirv \
         --emit-spirv build/add_2x2.spv \
         --emit-manifest build/add_2x2.manifest.json
```

The manifest is derived from the SPIR-V module rather than written by hand: entry point,
`LocalSize`, and every `StorageBuffer` global variable with binding, descriptor set,
element count and byte size. Buffers are sorted by `(descriptor_set, binding)` and the
field order is fixed, so the same graph always produces the same bytes. Every buffer is
bound to descriptor set 0; the last storage buffer is the output. The compiler validates
the manifest before writing it, and the runtime runs the same validator before reading it,
so a truncated or hand-edited manifest is rejected with a message instead of a crash.

The schema is `schemas/kernel-manifest-v1.json`, the ADR is 0006 and the golden is
`tests/golden/add_2x2_manifest.golden`.
