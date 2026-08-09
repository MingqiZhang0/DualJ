// RUN: standalone-opt %s | standalone-opt | FileCheck %s

module {
  func.func @binding_assignment() {
    %a = duj.binding.declare : !duj.binding<"f64">
    %b = duj.binding.declare : !duj.binding<"f64">

    duj.binding.assign %a, %b : !duj.binding<"f64">

    %v0 = duj.binding.declare : !duj.binding<"vector_f64">
    %v1 = duj.binding.declare : !duj.binding<"vector_f64">

    duj.binding.assign %v0, %v1 : !duj.binding<"vector_f64">

    return
  }
}

// CHECK-LABEL: func.func @binding_assignment()
// CHECK: %[[A:.*]] = duj.binding.declare : !duj.binding<"f64">
// CHECK: %[[B:.*]] = duj.binding.declare : !duj.binding<"f64">
// CHECK: duj.binding.assign %[[A]], %[[B]] : !duj.binding<"f64">
// CHECK: %[[V0:.*]] = duj.binding.declare : !duj.binding<"vector_f64">
// CHECK: %[[V1:.*]] = duj.binding.declare : !duj.binding<"vector_f64">
// CHECK: duj.binding.assign %[[V0]], %[[V1]] : !duj.binding<"vector_f64">
