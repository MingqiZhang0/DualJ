// RUN: not standalone-opt %s 2>&1 | FileCheck %s

module {
  func.func @invalid_binding_kind() {
    %x = duj.binding.declare : !duj.binding<"bogus">
    return
  }
}

// CHECK: uses unsupported DualJ binding kind "bogus"
