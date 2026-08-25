import os
import pathlib
import subprocess
import sys


def invoke(executable, *arguments):
    return subprocess.run(
        [executable, *arguments],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        check=False,
    )


binary = pathlib.Path(sys.argv[1])

welcome = (
    "Welcome to DualJ.\n\n"
    "DualJ is an experimental programming language for scientific and systems programming,\n"
    "with explicit semantics, safe data and memory handling, and controllable high-performance execution.\n\n"
    "Program semantics and execution policy are kept separate: policy may change how a program runs,\n"
    "but not what the program means.\n\n"
    "Run 'dualj --help' to see available commands.\n"
)
bare = invoke(binary)
assert bare.returncode == 0, bare
assert bare.stdout == welcome, repr(bare.stdout)
assert bare.stderr == "", repr(bare.stderr)

unknown = invoke(binary, "something")
assert unknown.returncode == 2, unknown
assert unknown.stdout == "", repr(unknown.stdout)
assert unknown.stderr == 'dualj: unknown command "something"\n', repr(
    unknown.stderr
)

help_result = invoke(binary, "--help")
assert help_result.returncode == 0, help_result
assert help_result.stdout.startswith("dualj - the DualJ source toolchain\n"), repr(
    help_result.stdout
)
assert help_result.stderr == "", repr(help_result.stderr)

short_help = invoke(binary, "-h")
assert short_help.returncode == 0, short_help
assert short_help.stdout == help_result.stdout, "-h output differs from --help"
assert short_help.stderr == "", repr(short_help.stderr)

version = invoke(binary, "--version")
assert version.returncode == 0, version
assert version.stdout == (
    "dualj 0.0.2\n"
    "Internal development release. Features, behavior, and interfaces are subject to change.\n"
    "2026.08.25  Mingqi Zhang\n"
), repr(version.stdout)
assert version.stderr == "", repr(version.stderr)

where = invoke(binary, "--where")
assert where.returncode == 0, where
assert where.stdout == f"{os.path.realpath(binary)}\n", repr(where.stdout)
assert where.stderr == "", repr(where.stderr)

invalid = {
    ("--help", "extra"): "dualj: --help does not accept arguments\n",
    ("-h", "extra"): "dualj: -h does not accept arguments\n",
    ("--version", "extra"): "dualj: --version does not accept arguments\n",
    ("--where", "extra"): "dualj: --where does not accept arguments\n",
}
for arguments, diagnostic in invalid.items():
    result = invoke(binary, *arguments)
    assert result.returncode == 2, (arguments, result)
    assert result.stdout == "", (arguments, repr(result.stdout))
    assert result.stderr == diagnostic, (arguments, repr(result.stderr))

print("DUALJ_INFORMATIONAL_CONTRACT_PASS")
