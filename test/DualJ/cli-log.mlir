// CLI -log local tool logging (0.0.1). Positive lanes: default sibling
// log, append, etu run/check, custom path, tee terminal output.
// RUN: rm -f %t.duj %t.log %t.custom.log %t.invalid.duj %t.invalid.log %t.missing.log %t.unsupported.duj %t.unsupported.log %t.nolog.duj %t.nolog.log %t.hello.log
// RUN: cp %S/../../examples/hello.duj %t.duj
// RUN: dualj -log run %t.duj | FileCheck %s --check-prefix=RUNOK
// RUN: FileCheck %s --check-prefix=LOGENTRY --input-file=%t.log
// RUN: grep -c "DualJ Tool Log" %t.log | FileCheck %s --check-prefix=ONCE
// RUN: dualj -log etu=ms run %t.duj | FileCheck %s --check-prefix=MSLINE
// RUN: grep -c "DualJ Tool Log" %t.log | FileCheck %s --check-prefix=TWICE
// RUN: FileCheck %s --check-prefix=LOGMS --input-file=%t.log
// RUN: not grep "saved to" %t.log
// RUN: dualj -log check %t.duj | FileCheck %s --check-prefix=CHECKOK
// RUN: FileCheck %s --check-prefix=LOGCHECK --input-file=%t.log
// RUN: dualj -log etu=ms check %t.duj | FileCheck %s --check-prefix=CHECKOK
// RUN: FileCheck %s --check-prefix=LOGETUCHECK --input-file=%t.log
// RUN: dualj -log run %t.duj %t.custom.log | FileCheck %s --check-prefix=CUSTOM
// RUN: FileCheck %s --check-prefix=LOGCUSTOM --input-file=%t.custom.log
// RUNOK: {{.*}}execution Normal
// RUNOK: execution time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}} | total run time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}}{{$}}
// RUNOK: log file {{.*}}.log saved to {{.*}}
// LOGENTRY: version: dualj 0.0.3
// LOGENTRY: timestamp: {{[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]T[0-9][0-9]:[0-9][0-9]:[0-9][0-9][+-][0-9][0-9]:[0-9][0-9]}}
// LOGENTRY: mode: run
// LOGENTRY: source: {{.*}}.duj
// LOGENTRY: working_directory: {{.*}}
// LOGENTRY: etu: auto
// LOGENTRY: STDOUT
// LOGENTRY: Hello from DualJ
// LOGENTRY: STDERR
// LOGENTRY: exit_code: 0
// LOGENTRY: execution_status: Normal
// LOGENTRY: execution_time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}}
// ONCE: 1
// MSLINE: execution time: {{[0-9]+\.[0-9][0-9][0-9]}} ms | total run time: {{[0-9]+\.[0-9][0-9][0-9] (ns|μs|ms|s)}}{{$}}
// TWICE: 2
// LOGMS: etu: ms
// LOGMS: execution_time: {{[0-9]+\.[0-9][0-9][0-9]}} ms
// CHECKOK: {{.*}}: check OK
// CHECKOK: log file {{.*}} saved to {{.*}}
// LOGCHECK: mode: check
// LOGCHECK: execution_status: N/A
// LOGCHECK: execution_time: N/A
// LOGETUCHECK: etu: ms
// CUSTOM: log file {{.*}}custom.log saved to {{.*}}custom.log
// LOGCUSTOM: mode: run
// LOGCUSTOM: exit_code: 0
//
// Failure lanes: real DualJ failure exit codes are preserved; the log
// records them; NO successful save-confirmation is printed.
// RUN: cp %S/../../examples/invalid.duj %t.invalid.duj
// RUN: not dualj -log check %t.invalid.duj 2>&1 | FileCheck %s --check-prefix=INVALID
// INVALID: {{.*}}invalid.duj:10:13: error: canonical callable signature mismatch
// INVALID-NOT: knowledge-incomplete
// INVALID-NOT: log file .* saved to
// RUN: FileCheck %s --check-prefix=LOGINVALID --input-file=%t.invalid.log
// LOGINVALID: exit_code: 4
// RUN: not dualj -log check %t.missing.duj 2>&1 | FileCheck %s --check-prefix=MISSING
// MISSING: {{.*}}missing.duj: error: cannot load source file: no such file
// MISSING-NOT: log file .* saved to
// RUN: FileCheck %s --check-prefix=LOGMISSING --input-file=%t.missing.log
// LOGMISSING: exit_code: 3
// RUN: cp %S/../../examples/unsupported.duj %t.unsupported.duj
// RUN: not dualj -log run %t.unsupported.duj 2>&1 | FileCheck %s --check-prefix=NOTEXEC
// NOTEXEC: {{.*}}valid source, but reference engine cannot execute this entry
// NOTEXEC-NOT: log file .* saved to
// RUN: FileCheck %s --check-prefix=LOGNOTEXEC --input-file=%t.unsupported.log
// LOGNOTEXEC: exit_code: 5
//
// Log I/O failure: exit 10, fail closed BEFORE the operation, no fallback.
// RUN: not dualj -log run %t.hello.duj %t.missing-dir/out.log 2>&1 | FileCheck %s --check-prefix=OPENFAIL
// OPENFAIL: dualj: log file could not be created or written:
// RUN: not ls %t.hello.log
//
// Non-log regression: no -log means no log file.
// RUN: cp %S/../../examples/hello.duj %t.nolog.duj
// RUN: dualj run %t.nolog.duj > /dev/null
// RUN: not ls %t.nolog.log
//
// Rejections (all exit 2).
// RUN: not dualj -log 2>&1 | FileCheck %s --check-prefix=USAGE
// RUN: not dualj -log run 2>&1 | FileCheck %s --check-prefix=USAGE
// RUN: not dualj -log -log run %t.duj 2>&1 | FileCheck %s --check-prefix=USAGE
// RUN: not dualj run -log %t.duj 2>&1 | FileCheck %s --check-prefix=USAGE2
// RUN: not dualj run %t.duj -log 2>&1 | FileCheck %s --check-prefix=USAGE2
// RUN: not dualj -log run %t.duj %t.a.log %t.b.log 2>&1 | FileCheck %s --check-prefix=USAGE
// RUN: not dualj -log --version 2>&1 | FileCheck %s --check-prefix=USAGE
// RUN: not dualj -log --help 2>&1 | FileCheck %s --check-prefix=USAGE
// RUN: not dualj -log etu=banana run %t.duj 2>&1 | FileCheck %s --check-prefix=BADUNIT
// RUN: not dualj -log etu=ms etu=s run %t.duj 2>&1 | FileCheck %s --check-prefix=USAGE
// RUN: not dualj etu=ms check %t.duj 2>&1 | FileCheck %s --check-prefix=ETUCHECK
// USAGE: dualj: -log usage: dualj -log [etu=<unit>] run|check <file.duj> [<log-file>]
// USAGE2: dualj: run expects exactly one source file argument
// BADUNIT: dualj: unknown execution time unit
// ETUCHECK: dualj: etu=<unit> is only valid as: etu=<unit> run <file.duj>
