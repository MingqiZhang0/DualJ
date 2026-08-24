import pathlib
import re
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
hello = pathlib.Path(sys.argv[2])
invalid = pathlib.Path(sys.argv[3])
unsupported = pathlib.Path(sys.argv[4])
missing = pathlib.Path(sys.argv[5])

duration = r"([0-9]+\.[0-9]{3}) (ns|μs|ms|s)"
timing_line = re.compile(
    rf"^execution time: {duration} \| total run time: {duration}$"
)

successful = invoke(binary, "run", hello)
assert successful.returncode == 0, successful
assert successful.stderr == "", repr(successful.stderr)
lines = successful.stdout.splitlines()
assert lines[:2] == ["Hello from DualJ", f"{hello}: execution Normal"], lines
assert len(lines) == 3, lines
match = timing_line.fullmatch(lines[2])
assert match is not None, lines[2]
assert successful.stdout.count("execution time:") == 1, successful.stdout
assert successful.stdout.count("total run time:") == 1, successful.stdout

scales = {"ns": 1e-9, "μs": 1e-6, "ms": 1e-3, "s": 1.0}
execution = float(match.group(1)) * scales[match.group(2)]
total = float(match.group(3)) * scales[match.group(4)]
total_quantum = 0.001 * scales[match.group(4)]
assert execution >= 0.0 and total >= 0.0, match.groups()
# The formatter truncates to three fractional digits. One total-display
# quantum accounts for that presentation loss without imposing a wall-clock
# performance threshold.
assert total + total_quantum >= execution, match.groups()

for source, expected_exit in (
    (invalid, 4),
    (unsupported, 5),
    (missing, 3),
):
    failed = invoke(binary, "run", source)
    assert failed.returncode == expected_exit, (source, failed)
    combined = failed.stdout + failed.stderr
    assert "execution time:" not in combined, (source, combined)
    assert "total run time:" not in combined, (source, combined)

print("DUALJ_RUN_TIMING_CONTRACT_PASS")
