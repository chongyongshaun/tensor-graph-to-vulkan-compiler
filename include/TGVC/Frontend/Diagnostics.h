#ifndef TGVC_FRONTEND_DIAGNOSTICS_H
#define TGVC_FRONTEND_DIAGNOSTICS_H

#include <string>
#include <string_view>

namespace tgvc::frontend {

// Stable rejection categories shared by every frontend. The codes mirror the
// rejection taxonomy frozen in schemas/tgvc-operators-v1.json so a test or a
// script can classify a failure without parsing prose.
enum class DiagnosticCode {
  UnsupportedOperator,
  UnsupportedDtype,
  UnsupportedRank,
  DynamicDimension,
  UnsupportedAttribute,
  MalformedGraph,
};

std::string_view diagnosticCodeName(DiagnosticCode code);
std::string_view diagnosticRemediation(DiagnosticCode code);

struct GraphDiagnostic {
  DiagnosticCode code;
  std::string graph;
  std::string field;
  std::string message;

  std::string toString() const;
};

std::string formatGraphDiagnostic(DiagnosticCode code, std::string_view graph,
                                  std::string_view field, std::string_view message);

} // namespace tgvc::frontend

#endif // TGVC_FRONTEND_DIAGNOSTICS_H
