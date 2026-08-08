#include "DualJ/DualJDialect.h"
#include "DualJ/DualJOps.h"
#include "DualJ/DualJTypes.h"

using namespace mlir;
using namespace mlir::duj;

#include "DualJ/DualJOpsDialect.cpp.inc"

void DualJDialect::initialize() {
  addOperations<
#define GET_OP_LIST
#include "DualJ/DualJOps.cpp.inc"
      >();

  registerTypes();
}
