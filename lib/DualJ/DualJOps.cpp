#include "DualJ/DualJOps.h"
#include "DualJ/DualJDialect.h"
#include "DualJ/DualJTypes.h"

#include "mlir/IR/Builders.h"
#include "mlir/IR/OpImplementation.h"

using namespace mlir;
using namespace mlir::duj;

#define GET_OP_CLASSES
#include "DualJ/DualJOps.cpp.inc"

namespace {

bool isSupportedMvmBindingKind(llvm::StringRef kind) {
  return kind == "f64" ||
         kind == "i64" ||
         kind == "bool" ||
         kind == "vector_f64";
}

LogicalResult verifySupportedMvmBindingKind(
    Operation* op,
    BindingType type) {
  if (isSupportedMvmBindingKind(type.getKind()))
    return success();

  return op->emitOpError()
         << "uses unsupported DualJ binding kind \""
         << type.getKind() << "\"";
}

} // namespace

LogicalResult BindingDeclareOp::verify() {
  const auto type =
      llvm::cast<BindingType>(
          getBinding().getType());

  return verifySupportedMvmBindingKind(
      getOperation(),
      type);
}

LogicalResult BindingAssignOp::verify() {
  const auto sourceType =
      llvm::cast<BindingType>(
          getSource().getType());

  const auto destinationType =
      llvm::cast<BindingType>(
          getDestination().getType());

  if (sourceType != destinationType) {
    return emitOpError()
           << "requires source and destination to have "
              "the same binding type";
  }

  return verifySupportedMvmBindingKind(
      getOperation(),
      sourceType);
}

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
