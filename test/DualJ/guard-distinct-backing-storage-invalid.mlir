// RUN: not standalone-opt %s 2>&1 | FileCheck %s

module {
  func.func @test(%a: memref<4xf64>, %b: memref<4xf64>) {
    %pass, %cert = duj.guard.distinct_backing_storage %a, %b
      : memref<4xf64>, memref<4xf64>
      -> !duj.guard_cert<"wrong_kind">
    return
  }
}

// CHECK: error: 'duj.guard.distinct_backing_storage' op requires certificate kind "distinct_backing_storage", but got "wrong_kind"
