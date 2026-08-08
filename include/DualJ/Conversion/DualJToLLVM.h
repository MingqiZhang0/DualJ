#ifndef DUALJ_CONVERSION_DUALJTOLLVM_H
#define DUALJ_CONVERSION_DUALJTOLLVM_H

#include "mlir/IR/DialectRegistry.h"

namespace mlir::duj {

void registerConvertDualJToLLVMInterface(DialectRegistry &registry);

} // namespace mlir::duj

#endif // DUALJ_CONVERSION_DUALJTOLLVM_H
