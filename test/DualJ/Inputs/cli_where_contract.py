import os
import pathlib
import subprocess
import sys
import tempfile


def invoke(executable, *arguments):
    return subprocess.run(
        [executable, *arguments],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        check=False,
    )


binary = pathlib.Path(sys.argv[1])
expected = pathlib.Path(os.path.realpath(binary))

result = invoke(binary, "--where")
assert result.returncode == 0, result
assert result.stderr == "", result.stderr
assert result.stdout.endswith("\n"), repr(result.stdout)
assert len(result.stdout.splitlines()) == 1, repr(result.stdout)

reported = pathlib.Path(result.stdout[:-1])
assert reported.is_absolute(), reported
assert reported.is_file(), reported
assert reported == expected, (reported, expected)

for arguments in (
    ("--where", "extra"),
    ("check", "--where"),
    ("run", "--where"),
):
    rejected = invoke(binary, *arguments)
    assert rejected.returncode == 2, (arguments, rejected)
    assert rejected.stdout == "", (arguments, rejected.stdout)

with tempfile.TemporaryDirectory(prefix="dualj-where-") as directory:
    link = pathlib.Path(directory) / "dualj-link"
    link.symlink_to(expected)
    linked = invoke(link, "--where")
    assert linked.returncode == 0, linked
    assert linked.stderr == "", linked.stderr
    assert linked.stdout == f"{expected}\n", (linked.stdout, expected)

print("DUALJ_WHERE_CONTRACT_PASS")
