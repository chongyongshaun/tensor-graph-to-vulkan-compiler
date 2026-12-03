#ifndef TGVC_CONVERSION_LOWER_TO_LINALG_H
#define TGVC_CONVERSION_LOWER_TO_LINALG_H

#include "mlir/Pass/Pass.h"

#include <memory>

namespace tgvc {

std::unique_ptr<mlir::Pass> createLowerToLinalgPass();

} // namespace tgvc

#endif // TGVC_CONVERSION_LOWER_TO_LINALG_H
