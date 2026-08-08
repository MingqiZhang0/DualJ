#include "DualJ/DualJTypes.h"

#include "DualJ/DualJDialect.h"
#include "mlir/IR/Builders.h"
#include "mlir/IR/DialectImplementation.h"
#include "llvm/ADT/TypeSwitch.h"

using namespace mlir::duj;

#define GET_TYPEDEF_CLASSES
#include "DualJ/DualJOpsTypes.cpp.inc"

void DualJDialect::registerTypes() {
  addTypes<
#define GET_TYPEDEF_LIST
#include "DualJ/DualJOpsTypes.cpp.inc"
      >();
}
