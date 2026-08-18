// CLI etu=<unit> execution-time display override (0.0.1): presentation
// only. Positive lanes: each unit renders the timing line with the
// requested suffix; auto and the default form are adaptive.
// RUN: dualj run %S/../../examples/hello.duj | FileCheck %s --check-prefix=DEFAULT
// RUN: dualj etu=auto run %S/../../examples/hello.duj | FileCheck %s --check-prefix=DEFAULT
// RUN: dualj etu=ns run %S/../../examples/hello.duj | FileCheck %s --check-prefix=NS
// RUN: dualj etu=us run %S/../../examples/hello.duj | FileCheck %s --check-prefix=US
// RUN: dualj etu=ms run %S/../../examples/hello.duj | FileCheck %s --check-prefix=MS
// RUN: dualj etu=s run %S/../../examples/hello.duj | FileCheck %s --check-prefix=S
// DEFAULT: {{.*}}hello.duj: execution Normal
// DEFAULT: execution time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}}{{$}}
// NS: execution time: {{[0-9]+\.[0-9][0-9][0-9]}} ns{{$}}
// US: execution time: {{[0-9]+\.[0-9][0-9][0-9]}} μs{{$}}
// MS: execution time: {{[0-9]+\.[0-9][0-9][0-9]}} ms{{$}}
// S: execution time: {{[0-9]+\.[0-9][0-9][0-9]}} s{{$}}
//
// Negative lanes: etu is invalid everywhere except immediately before run
// (all exit 2; never silently ignored).
// RUN: not dualj etu=banana run %S/../../examples/hello.duj 2>&1 | FileCheck %s --check-prefix=BADUNIT
// RUN: not dualj etu=ms check %S/../../examples/hello.duj 2>&1 | FileCheck %s --check-prefix=BADPOS
// RUN: not dualj etu=ms --version 2>&1 | FileCheck %s --check-prefix=BADPOS
// RUN: not dualj etu=ms --help 2>&1 | FileCheck %s --check-prefix=BADPOS
// RUN: not dualj etu=ms etu=s run %S/../../examples/hello.duj 2>&1 | FileCheck %s --check-prefix=BADPOS
// RUN: not dualj etu=ms 2>&1 | FileCheck %s --check-prefix=BADPOS
// RUN: not dualj run etu=ms %S/../../examples/hello.duj 2>&1 | FileCheck %s --check-prefix=MISPLACED
// RUN: not dualj run %S/../../examples/hello.duj etu=ms 2>&1 | FileCheck %s --check-prefix=MISPLACED
// RUN: not dualj --etu=ms run %S/../../examples/hello.duj 2>&1 | FileCheck %s --check-prefix=UNKNOWN
// RUN: not dualj etu ms run %S/../../examples/hello.duj 2>&1 | FileCheck %s --check-prefix=UNKNOWN
// BADUNIT: dualj: unknown execution time unit "banana" (expected: auto, ns, us, ms, s)
// BADPOS: dualj: etu=<unit> is only valid as: etu=<unit> run <file.duj>
// MISPLACED: dualj: run expects exactly one source file argument
// UNKNOWN: dualj: unknown command
