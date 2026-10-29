# 0003. JSON is the canonical frontend; ONNX is an adapter

- **Status:** Accepted
- **Date:** 2026-11-11
- **Supersedes:** —
- **Superseded by:** —

## Context

The compiler needs a graph to compile. The obvious candidate is ONNX, because that is
where real models live. The problem is that ONNX brings a protobuf dependency, a large
operator set, optional attributes, dynamic-dimension metadata, and a version churn that
has nothing to do with this project. A compiler that can only be exercised by an ONNX
file cannot be tested quickly, and a conformance failure is then a failure somewhere
between protobuf parsing and Vulkan dispatch, which is a bad place to debug from.

The capability table already describes graphs in exactly seven operators with fully
specified attributes and shapes. That shape wants a small, hand-writable format.

## Decision

The canonical input is a JSON graph document defined by `schemas/tgvc-graph-v1.json`
(owned by TF-016). It names its inputs, its operators, their attributes and their static
shapes, and nothing else. ONNX support is an adapter: an importer that reads the subset of
ONNX the capability table covers and lowers it into the same `tgvc` dialect, with a
diagnostic for every unsupported construct.

The JSON form is what tests, fixtures and the CLI use. The ONNX form is what the
conformance models use.

## Alternatives considered

| Alternative | Why it lost |
|---|---|
| ONNX as the only frontend | Test graphs would need protobuf tooling; failures would be ambiguous; the MVP's rejection taxonomy would have to be expressed in ONNX terms |
| Protobuf of our own design | Same size as JSON plus a build dependency and a code generator; JSON is diffable in review |
| A Python builder API | Convenient for fixtures, but it hides the bytes in the package and makes review harder; a generator script can produce JSON instead |
| Textual MLIR as the user-facing input | Exposes the internal dialect as a public format and makes the frontend versioned twice |

## Consequences

- Every test fixture is a small readable JSON file that can be reviewed in a pull request.
- The ONNX importer is one component with one job: translate, or reject with a reason. It
  never re-implements the schema.
- Two formats can drift. The importer's conformance tests compare its output with the
  equivalent handwritten JSON, which is the check that keeps them aligned.
- The JSON schema becomes a versioned public interface. Changing it is a schema change,
  reviewed like code.

## Reversal cost

Medium. The JSON document is produced by fixtures, the CLI and the importer, and consumed
by the frontend. Replacing the canonical format means rewriting the schema, the fixtures
and the CLI surface, but not the passes.

## Enforcement

`schemas/tgvc-graph-v1.json` is the contract; the frontend rejects anything that does not
validate against it with `malformed_graph`. The ONNX importer's equivalence tests are
added with the importer (TF-E05) and are the reason the two paths stay honest.
