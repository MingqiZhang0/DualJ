// RUN: standalone-opt %s | standalone-opt | FileCheck %s

module {
  func.func @test(%a: memref<4xf64>, %b: memref<4xf64>) {
    %pass, %cert = duj.guard.distinct_backing_storage %a, %b
      : memref<4xf64>, memref<4xf64>
      -> !duj.guard_cert<"distinct_backing_storage">
    return
  }
}

// CHECK-LABEL: func.func @test(
// CHECK: %[[PASS:.*]], %[[CERT:.*]] = duj.guard.distinct_backing_storage
// CHECK-SAME: -> <"distinct_backing_storage">
// CHECK: return
