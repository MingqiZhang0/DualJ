#include "DualJ/DualJOps.h"
#include "DualJ/DualJDialect.h"
#include "DualJ/DualJTypes.h"

#include "mlir/IR/Builders.h"
#include "mlir/IR/OpImplementation.h"

using namespace mlir;
using namespace mlir::duj;

#define GET_OP_CLASSES
#include "DualJ/DualJOps.cpp.inc"

LogicalResult GuardDistinctBackingStorageOp::verify() {
  auto certType =
      llvm::cast<GuardCertType>(getCert().getType());

  if (certType.getKind() != "distinct_backing_storage") {
    return emitOpError()
           << "requires certificate kind "
              "\"distinct_backing_storage\", but got \""
           << certType.getKind() << "\"";
  }

  return success();
}
