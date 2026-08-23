// `dualj create` / `dualj c` source-file creation (0.0.1).
// Grammar: dualj create [-d] <file.duj>   (`c` is an exact alias)
// The -d option is valid ONLY before the target; postfix -d is invalid
// usage, never a reordered interpretation.
// RUN: rm -rf %t.create && mkdir -p %t.create/nested

// 1. `dualj create x.duj`: file created, file is empty.
// RUN: dualj create %t.create/a.duj | FileCheck %s --check-prefix=CHECK-CREATED-A
// RUN: test ! -s %t.create/a.duj
// CHECK-CREATED-A: {{.*}}a.duj: created{{$}}

// 2. `dualj c x.duj`: identical behavior through the same path.
// RUN: dualj c %t.create/b.duj | FileCheck %s --check-prefix=CHECK-CREATED-B
// RUN: test ! -s %t.create/b.duj
// CHECK-CREATED-B: {{.*}}b.duj: created{{$}}

// 3. `dualj create -d x.duj`: exact canonical default-main template.
// RUN: dualj create -d %t.create/c.duj | FileCheck %s --check-prefix=CHECK-CREATED-C
// RUN: FileCheck %s --check-prefix=CHECK-TEMPLATE --strict-whitespace < %t.create/c.duj
// CHECK-CREATED-C: {{.*}}c.duj: created{{$}}

// 4. `dualj c -d x.duj`: identical template through the alias.
// RUN: dualj c -d %t.create/d.duj | FileCheck %s --check-prefix=CHECK-CREATED-D
// RUN: FileCheck %s --check-prefix=CHECK-TEMPLATE --strict-whitespace < %t.create/d.duj
// CHECK-CREATED-D: {{.*}}d.duj: created{{$}}
// CHECK-TEMPLATE: function main() -> Unit{{$}}
// CHECK-TEMPLATE-NEXT:     (){{$}}
// CHECK-TEMPLATE-NEXT: end{{$}}

// 5. Nested path whose parent exists: the exact target is created.
// RUN: dualj create %t.create/nested/e.duj | FileCheck %s --check-prefix=CHECK-CREATED-E
// RUN: test ! -s %t.create/nested/e.duj
// CHECK-CREATED-E: {{.*}}e.duj: created{{$}}

// 6. Existing target: rejected (exit 11), original contents unchanged.
// RUN: printf 'sentinel-content\n' > %t.create/f.duj
// RUN: dualj create %t.create/f.duj > %t.exists.out 2> %t.exists.err; test $? -eq 11
// RUN: FileCheck %s --check-prefix=CHECK-EXISTS < %t.exists.err
// RUN: FileCheck %s --check-prefix=CHECK-SENTINEL < %t.create/f.duj
// CHECK-EXISTS: {{.*}}f.duj: error: cannot create source file: file already exists{{$}}
// CHECK-SENTINEL: sentinel-content{{$}}

// 7. Wrong extension: rejected, nothing created, no rename/append.
// RUN: dualj c %t.create/g.txt > /dev/null 2>&1; test $? -eq 2
// RUN: not dualj c %t.create/g.txt 2>&1 | FileCheck %s --check-prefix=CHECK-EXT
// RUN: test ! -e %t.create/g.txt
// RUN: test ! -e %t.create/g.txt.duj
// CHECK-EXT: dualj: create target must be a .duj source file: {{.*}}g.txt{{$}}

// 8. Missing target: rejected as invalid usage (exit 2).
// RUN: dualj create > /dev/null 2>&1; test $? -eq 2
// RUN: dualj c > /dev/null 2>&1; test $? -eq 2
// RUN: dualj create -d > /dev/null 2>&1; test $? -eq 2
// RUN: dualj c -d > /dev/null 2>&1; test $? -eq 2
// RUN: not dualj create 2>&1 | FileCheck %s --check-prefix=CHECK-USAGE
// CHECK-USAGE: dualj: create usage: dualj create [-d] <file.duj>{{$}}

// 9. Postfix option: `dualj create x.duj -d` / `dualj c x.duj -d` are
// invalid usage (exit 2) and create NOTHING.
// RUN: dualj create %t.create/h.duj -d > /dev/null 2>&1; test $? -eq 2
// RUN: test ! -e %t.create/h.duj
// RUN: dualj c %t.create/h2.duj -d > /dev/null 2>&1; test $? -eq 2
// RUN: test ! -e %t.create/h2.duj

// 10. Unknown/extra arguments: rejected, nothing created.
// RUN: dualj create %t.create/i.duj extra > /dev/null 2>&1; test $? -eq 2
// RUN: test ! -e %t.create/i.duj
// RUN: dualj c %t.create/i2.duj extra > /dev/null 2>&1; test $? -eq 2
// RUN: test ! -e %t.create/i2.duj
// RUN: dualj create -d %t.create/i3.duj extra > /dev/null 2>&1; test $? -eq 2
// RUN: test ! -e %t.create/i3.duj
// RUN: dualj create --unknown %t.create/i4.duj > /dev/null 2>&1; test $? -eq 2
// RUN: test ! -e %t.create/i4.duj

// 11. The default template is valid DualJ through the ONE canonical
// source-validity path (dualj check), and runs on the reference engine.
// RUN: dualj check %t.create/c.duj | FileCheck %s --check-prefix=CHECK-TEMPLATE-VALID
// RUN: dualj run %t.create/c.duj | FileCheck %s --check-prefix=CHECK-TEMPLATE-EXEC
// CHECK-TEMPLATE-VALID: {{.*}}c.duj: check OK{{$}}
// CHECK-TEMPLATE-EXEC: {{.*}}c.duj: execution Normal{{$}}
