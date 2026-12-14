# Chapter 2: Background and related work

## 2.1 Scope of the chapter

This chapter introduces the three fields TGVC sits between — tensor graph compilers,
multi-level compiler infrastructure, and Vulkan compute — and positions the project against
existing systems. Every non-trivial claim is collected in
[claim-ledger.md](claim-ledger.md) with its public source. The comparison table is in
[related-work.md](related-work.md).

## 2.2 Tensor graphs and static-shape compilation

A tensor graph is a data-flow program whose nodes are operations on multi-dimensional arrays
and whose edges are tensors. The shape and element type of every tensor are part of its type.
A compiler for such graphs rewrites the graph into a form executable on a target device.

This project deliberately restricts the input language: static shapes, `float32` only, and
seven operators (Constant, Add, Mul, ReLU, MatMul, Reshape, Transpose). The restriction is the
experiment: it makes the whole pipeline, including its failure modes, explainable and
reproducible. The canonical JSON form is introduced in the ONNX style but is not the ONNX
format; ONNX is cited as the origin of the operator-set idea, not as an input standard this
project implements [C1].

## 2.3 Compiler infrastructure and MLIR

LLVM demonstrated that a shared, typed intermediate representation with reusable passes can
serve many front ends and back ends [C2]. MLIR generalises that idea to several abstraction
levels: dialects define operations, types and attributes, and progressive lowering moves a
program from a high-level dialect to a low-level one, with shared infrastructure underneath
[C3]. MLIR ships a SPIR-V dialect and serialisation support, which makes it a natural vehicle
for a bounded lowering pipeline [C6].

A key design consequence is that the tensor representation can be *the project's own*: a
custom `tgvc` dialect carries ranked `float32` tensors and operations, then lowers through
standard dialects to SPIR-V. This is similar in spirit to the MLIR tutorials [C4], but the
tutorials end at a pedagogical dialect or simple executable; TGVC continues to a real GPU
runtime and tests the result numerically.

## 2.4 GPU compute through Vulkan and SPIR-V

SPIR-V is a portable intermediate binary language used by graphics and compute APIs, including
Vulkan [C5]. Vulkan exposes compute through pipelines: a shader module (SPIR-V), a descriptor
layout and descriptor sets describing buffer bindings, a pipeline layout, and a command buffer
containing dispatches with a workgroup configuration [C7]. Memory is explicit: buffers are
allocated, bound to device memory, uploaded, dispatched against, and read back.

These mechanics shape the runtime design. A single-dispatch kernel needs one shader module,
one pipeline with push constants or descriptors, one compute queue, and explicit buffer
lifecycle. The project implements exactly that, with a deliberately small surface: no
multi-queue scheduling, no image objects, no vendor-specific extensions. The target profile
captures device limits and conservative cost estimates as data [C8], not as hard-coded
architecture assumptions.

## 2.5 Optimisation, scheduling and memory planning

Two optimisations dominate the scope of this project. Canonicalisation and fusion reduce the
number of operations and therefore dispatches; static memory planning reduces peak intermediate
memory. Both are evaluated by ablation against the unoptimised pipeline, and scheduling is
evaluated against a naive fixed schedule. This framing follows common compiler-evaluation
practice rather than introducing new optimisation theory.

## 2.6 Positioning of the project

The narrow contribution is an **end-to-end, bounded, reproducible compiler with a documented
evaluation**:

1. a canonical JSON graph frontend with stable diagnostic categories and remediation text;
2. a custom MLIR dialect and lowering to SPIR-V;
3. a minimal Vulkan runtime that executes the generated kernel;
4. a host reference interpreter and differential tests that establish numerical correctness;
5. target profiles and ablations for optimisation and scheduling experiments.

The project does not claim novelty in IR design, progress beyond the cited compilers, or
superiority over production GPU/machine-learning compilers. Its validity is that all of the
above is small enough to check and repeat. The limitations are explicit: static shapes only,
`float32` only, seven operators, and a single-dispatch execution baseline. These claims are
tracked in the ledger, and any future claim added to the dissertation should be added there
first.

## Works cited

- [C1] ONNX IR and operator documentation (public).
- [C2] LLVM: Lattner and Adve, *LLVM: A Compilation Framework for Lifelong Program Analysis
  and Transformation*, CGO 2004.
- [C3] MLIR: Lattner et al., *MLIR: Scaling Compiler Infrastructure for Domain Specific
  Computation*, CGO 2021, and the MLIR language reference.
- [C4] MLIR Toy tutorial; LLVM Kaleidoscope tutorial.
- [C5] Khronos SPIR-V specification.
- [C6] MLIR SPIR-V dialect documentation.
- [C7] Khronos Vulkan specification (compute pipelines, descriptors, memory).
- [C8] TGVC target profile schema in this repository; Vulkan device queries are not cost
  queries.

Full URLs and the per-claim mapping are in [claim-ledger.md](claim-ledger.md).
