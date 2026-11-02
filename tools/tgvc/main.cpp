// tgvc — command-line entry point.
//
// At this stage the tool only answers "what am I?", which is enough to prove the
// build, install and test wiring end to end. The verbs listed in the usage text are
// the shapes fixed by docs/ARCHITECTURE.md section 11; each one lands with its
// owning ticket and replaces a placeholder line here.

#include "TGVC/Support/Version.h"

#include <iostream>
#include <string_view>

namespace {

constexpr std::string_view kUsage = R"(Usage: tgvc <command> [options]

Commands:
  compile   Compile a JSON graph into a package
  run       Execute a package on a Vulkan device
  inspect   Print the plan, target profile and memory layout of a package
  verify    Check a graph or package without executing it

Options:
  -h, --help      Print this help
  -V, --version   Print the compiler version
)";

constexpr int kExitUsage = 2;

} // namespace

int main(int argc, char** argv) {
  for (int index = 1; index < argc; ++index) {
    const std::string_view argument = argv[index];
    if (argument == "--version" || argument == "-V") {
      std::cout << tgvc::support::versionString() << '\n';
      return 0;
    }
    if (argument == "--help" || argument == "-h") {
      std::cout << kUsage;
      return 0;
    }
    std::cerr << "tgvc: unknown option '" << argument << "'\n" << kUsage;
    return kExitUsage;
  }

  std::cout << kUsage;
  return 0;
}
