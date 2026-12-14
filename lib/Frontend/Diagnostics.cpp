#include "TGVC/Frontend/Diagnostics.h"

namespace tgvc::frontend {

std::string_view diagnosticCodeName(DiagnosticCode code) {
  switch (code) {
  case DiagnosticCode::UnsupportedOperator:
    return "unsupported_operator";
  case DiagnosticCode::UnsupportedDtype:
    return "unsupported_dtype";
  case DiagnosticCode::UnsupportedRank:
    return "unsupported_rank";
  case DiagnosticCode::DynamicDimension:
    return "dynamic_dimension";
  case DiagnosticCode::UnsupportedAttribute:
    return "unsupported_attribute";
  case DiagnosticCode::MalformedGraph:
    return "malformed_graph";
  }
  return "malformed_graph";
}

std::string_view diagnosticRemediation(DiagnosticCode code) {
  switch (code) {
  case DiagnosticCode::UnsupportedOperator:
    return "use one of Constant, Add, Mul, ReLU, MatMul, Reshape or Transpose, or move this "
           "node outside the compiled region";
  case DiagnosticCode::UnsupportedDtype:
    return "convert the tensor or literal to float32; no other dtype is supported";
  case DiagnosticCode::UnsupportedRank:
    return "use a tensor of rank 1 to 4; MatMul operands must be rank 2";
  case DiagnosticCode::DynamicDimension:
    return "replace the dimension with a positive integer literal, or compile one specialized "
           "graph per fixed shape";
  case DiagnosticCode::UnsupportedAttribute:
    return "remove the attribute or express the operation using only the fields in "
           "schemas/tgvc-graph-v1.json";
  case DiagnosticCode::MalformedGraph:
    return "fix the field named above so the document matches schemas/tgvc-graph-v1.json";
  }
  return "fix the field named above so the document matches schemas/tgvc-graph-v1.json";
}

std::string GraphDiagnostic::toString() const {
  return formatGraphDiagnostic(code, graph, field, message);
}

std::string formatGraphDiagnostic(DiagnosticCode code, std::string_view graph,
                                  std::string_view field, std::string_view message) {
  std::string text(diagnosticCodeName(code));
  if (!graph.empty()) {
    text += ": ";
    text += graph;
  }
  if (!field.empty()) {
    text += ": ";
    text += field;
  }
  text += ": ";
  text += message;
  text += " (suggestion: ";
  text += diagnosticRemediation(code);
  text += ")";
  return text;
}

} // namespace tgvc::frontend
