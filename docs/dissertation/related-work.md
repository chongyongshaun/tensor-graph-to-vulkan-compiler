# Related work comparison (TF-082)

This table positions TGVC without claiming equivalence in scope. "Overlap" describes the idea
that is shared; "Difference" describes what TGVC deliberately does not attempt.

| System | Class | Input and representation | GPU / Vulkan path | Validation focus | Overlap with TGVC | Difference from TGVC |
|---|---|---|---|---|---|---|
| MLIR Toy tutorial [C4] | Teaching walk-through | Toy language to a Toy/MLIR dialect | None (tutorial ends at dialects) | Compiler construction steps | Progressive lowering, dialect design, verification | TGVC is an end-to-end tensor compiler with a SPIR-V/Vulkan runtime and differential tests |
| LLVM Kaleidoscope [C4] | Teaching walk-through | Simple language to LLVM IR and JIT | None | Front-end construction | Parser, IR, pass ideas | Not a tensor graph compiler and has no GPU target |
| IREE [C9] | MLIR-based end-to-end ML compiler | ML models via StableHLO/other frontends, MLIR-based lowering | Has Vulkan/SPIR-V and other backends | Broad model coverage and performance | MLIR-based progressive lowering to SPIR-V | Far larger operator/model scope and infrastructure; TGVC is a bounded, fully inspectable subset |
| TVM [C10] | ML compiler with graph optimisation and schedules | Computation graphs and tensor expressions | Multiple backends and code generators | Graph optimisation, auto-tuning, deployment | Graph-level rewrite/scheduling ideas | TVM covers a much broader set of models, targets, and tuning; TGVC has one small static operator set and no auto-tuning |
| OpenXLA / XLA [C11] | Production ML compiler | HLO graph IR | Accelerator backends including GPU | Performance and production deployment | Multi-level lowering from graph to device code | TGVC makes no performance-superiority claim and does not cover production model or dynamic-shape requirements |
| PyTorch Inductor / TorchDynamo [C12] | Production ML compiler | Python bytecode and FX graphs | Generated kernels for accelerators | Performance, broad model support | Compile a graph and execute generated kernels | Dynamic Python frontend and large operator coverage versus TGVC's static JSON subset and minimal runtime |
| ONNX Runtime [C13] | Production inference engine | ONNX models, execution-provider graph partitioning | Execution providers for multiple hardware backends | Deployment, throughput, provider integration | ONNX-style graph and inference execution | TGVC does not aim for production model compatibility or a provider ecosystem; its frontend validates and explains a tiny frozen subset |
| TensorFlow Lite GPU delegate [C14] | Mobile inference framework | TensorFlow Lite models | GPU delegate with backend kernels | Mobile deployment and latency | Running static tensor graphs on a GPU | TLite GPU delegate is a mobile framework; TGVC is a small compiler and evaluation harness with explicit differential tests |
| NVIDIA TensorRT [C15] | Vendor inference optimiser | TensorRT networks, vendor formats | NVIDIA GPUs, vendor SDK | Inference performance | Graph optimisation and kernel generation | TGVC uses portable Vulkan/SPIR-V and no vendor internals; no vendor-specific techniques or claims |
| ncnn / MNN [C16] | Mobile inference engines | Model files and hand-written kernels | Vulkan and other backends | Mobile inference performance | Tensor operations executed through Vulkan | These are kernel libraries/runtimes rather than a documented multi-level compiler; TGVC focuses on explicit lowering and evaluation |
| glslang, DXC, SPIRV-Tools [C17] | Shader toolchains | GLSL/HLSL/SPIR-V | Shader compilation and validation | Language correctness and binary validation | SPIR-V production and validation | Infrastructure only; they do not compile tensor graphs |

## Reading the table

- **Tutorials** explain how to build compilers; TGVC borrows their dialect and lowering
  discipline but adds a real target path and tests.
- **General ML compilers** cover vastly more models, operators, and hardware. TGVC does not
  compete on coverage; it provides a small, fully inspected pipeline with a reproducible
  evaluation.
- **Production inference frameworks** optimise deployment and vendor performance. TGVC avoids
  vendor-specific material and evaluates only its documented static subset.

Source identifiers [C4]–[C17] are resolved in [claim-ledger.md](claim-ledger.md). The table's
claims are intentionally hedged to what public documentation supports; no proprietary Arm
material or undocumented vendor implementation detail is used.
