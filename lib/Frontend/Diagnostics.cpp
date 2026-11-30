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
  return text;
}

} // namespace tgvc::frontend
