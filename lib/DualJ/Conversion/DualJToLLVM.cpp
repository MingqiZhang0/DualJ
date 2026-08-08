#include "DualJ/Conversion/DualJToLLVM.h"

#include "DualJ/DualJDialect.h"
#include "DualJ/DualJOps.h"

#include "mlir/Conversion/ConvertToLLVM/ToLLVMInterface.h"
#include "mlir/Conversion/LLVMCommon/MemRefBuilder.h"
#include "mlir/Conversion/LLVMCommon/Pattern.h"
#include "mlir/Dialect/LLVMIR/LLVMDialect.h"

using namespace mlir;

namespace {

struct RuntimeDistinctBackingStorageOpLowering
    : public ConvertOpToLLVMPattern<
          duj::RuntimeDistinctBackingStorageOp> {
  using ConvertOpToLLVMPattern<
      duj::RuntimeDistinctBackingStorageOp>::ConvertOpToLLVMPattern;

  LogicalResult
  matchAndRewrite(duj::RuntimeDistinctBackingStorageOp op,
                  OpAdaptor adaptor,
                  ConversionPatternRewriter &rewriter) const override {
    Location loc = op.getLoc();

    MemRefDescriptor lhsDescriptor(adaptor.getLhs());
    MemRefDescriptor rhsDescriptor(adaptor.getRhs());

    Value lhsRoot = lhsDescriptor.allocatedPtr(rewriter, loc);
    Value rhsRoot = rhsDescriptor.allocatedPtr(rewriter, loc);

    Value pass = LLVM::ICmpOp::create(
        rewriter,
        loc,
        LLVM::ICmpPredicate::ne,
        lhsRoot,
        rhsRoot);

    rewriter.replaceOp(op, pass);
    return success();
  }
};

struct DualJToLLVMDialectInterface
    : public ConvertToLLVMPatternInterface {
  using ConvertToLLVMPatternInterface::
      ConvertToLLVMPatternInterface;

  void loadDependentDialects(MLIRContext *context) const final {
    context->loadDialect<LLVM::LLVMDialect>();
  }

  void populateConvertToLLVMConversionPatterns(
      ConversionTarget &target,
      LLVMTypeConverter &typeConverter,
      RewritePatternSet &patterns) const final {
    patterns.add<RuntimeDistinctBackingStorageOpLowering>(
        typeConverter);
  }
};

} // namespace

void mlir::duj::registerConvertDualJToLLVMInterface(
    DialectRegistry &registry) {
  registry.addExtension(
      +[](MLIRContext *context, duj::DualJDialect *dialect) {
        dialect->addInterfaces<DualJToLLVMDialectInterface>();
      });
}
