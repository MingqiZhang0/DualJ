// RUN: dualj --help | FileCheck %s --check-prefix=CHECK-HELP --strict-whitespace
// RUN: dualj --version | FileCheck %s --check-prefix=CHECK-VERSION --strict-whitespace
// RUN: dualj > %t.welcome.out 2> %t.welcome.err
// RUN: FileCheck %s --check-prefix=CHECK-WELCOME --strict-whitespace < %t.welcome.out
// RUN: test ! -s %t.welcome.err
// RUN: not dualj something > %t.unknown.out 2> %t.unknown.err
// RUN: test ! -s %t.unknown.out
// RUN: FileCheck %s --check-prefix=CHECK-UNKNOWN --strict-whitespace < %t.unknown.err
// RUN: %python %S/Inputs/cli_informational_contract.py "%duj_tool_binary" | FileCheck %s --check-prefix=CHECK-INFORMATIONAL
// The six USAGE lines, whole lines, with exact whitespace: every
// description begins in the same column.
// CHECK-HELP: dualj check <file.duj>           analyze a source file for semantic validity{{$}}
// CHECK-HELP: dualj run <file.duj>             execute main() with the reference engine{{$}}
// CHECK-HELP: dualj etu=<unit> run <file.duj>  execute with a fixed execution-time display unit{{$}}
// CHECK-HELP: dualj create <file.duj>          create a new empty DualJ source file{{$}}
// CHECK-HELP: dualj create -d <file.duj>       create a source file with the default main function{{$}}
// CHECK-HELP: dualj c [-d] <file.duj>          alias of dualj create{{$}}
// CHECK-HELP: dualj --help                     show this help{{$}}
// CHECK-HELP: dualj --where                    print the path of the running DualJ executable{{$}}
// CHECK-HELP: dualj --version                  show the tool version{{$}}
// The EXECUTION TIME UNIT block, whole lines, with exact whitespace.
// CHECK-HELP: EXECUTION TIME UNIT:{{$}}
// CHECK-HELP:   auto  adaptive unit selection (default){{$}}
// CHECK-HELP:   ns    nanoseconds{{$}}
// CHECK-HELP:   us    microseconds (displayed as μs){{$}}
// CHECK-HELP:   ms    milliseconds{{$}}
// CHECK-HELP:   s     seconds{{$}}
// The LOGGING block, whole lines, with exact whitespace.
// CHECK-HELP: LOGGING:{{$}}
// CHECK-HELP:   dualj -log run <file.duj> [<log-file>]{{$}}
// CHECK-HELP:   dualj -log etu=<unit> run <file.duj> [<log-file>]{{$}}
// CHECK-HELP:   dualj -log check <file.duj> [<log-file>]{{$}}
// CHECK-HELP:   dualj -log etu=<unit> check <file.duj> [<log-file>]{{$}}
// CHECK-HELP:   default log: <source.duj> -> <source.log> (beside the source){{$}}
// CHECK-HELP:   existing log files are appended{{$}}
// CHECK-HELP:   custom log file follows the source argument{{$}}
// CHECK-HELP:   failed DualJ operations are recorded in the log{{$}}
// The EXIT CODES block, whole lines, with exact whitespace: numbers are
// right-aligned in a two-digit field so every description begins in the
// same column.
// CHECK-HELP:  0  success{{$}}
// CHECK-HELP:  1  tool informational query failed{{$}}
// CHECK-HELP:  2  invalid command-line usage{{$}}
// CHECK-HELP:  3  source file could not be loaded{{$}}
// CHECK-HELP:  4  source is not valid DualJ{{$}}
// CHECK-HELP:  5  valid DualJ, but unsupported by the reference engine{{$}}
// CHECK-HELP:  6  reference engine internal fault{{$}}
// CHECK-HELP:  7  execution resource limit exceeded{{$}}
// CHECK-HELP:  8  execution cancelled by the host{{$}}
// CHECK-HELP:  9  semantic analysis unavailable{{$}}
// CHECK-HELP: 10  log file could not be created or written{{$}}
// CHECK-HELP: 11  source file could not be created{{$}}
// The exact three-line version block, in order, whole lines, with
// exact whitespace (the two spaces before "Mingqi" are required).
// CHECK-VERSION: dualj 0.0.2{{$}}
// CHECK-VERSION: Internal development release. Features, behavior, and interfaces are subject to change.{{$}}
// CHECK-VERSION: 2026.08.18  Mingqi Zhang{{$}}
// CHECK-WELCOME: Welcome to DualJ.{{$}}
// CHECK-WELCOME-EMPTY:
// CHECK-WELCOME-NEXT: DualJ is an experimental programming language for scientific and systems programming,{{$}}
// CHECK-WELCOME-NEXT: with explicit semantics, safe data and memory handling, and controllable high-performance execution.{{$}}
// CHECK-WELCOME-EMPTY:
// CHECK-WELCOME-NEXT: Program semantics and execution policy are kept separate: policy may change how a program runs,{{$}}
// CHECK-WELCOME-NEXT: but not what the program means.{{$}}
// CHECK-WELCOME-EMPTY:
// CHECK-WELCOME-NEXT: Run 'dualj --help' to see available commands.{{$}}
// CHECK-UNKNOWN: dualj: unknown command "something"{{$}}
// CHECK-INFORMATIONAL: DUALJ_INFORMATIONAL_CONTRACT_PASS
