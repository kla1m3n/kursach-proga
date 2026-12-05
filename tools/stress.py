"""Repeat concurrency scenarios to detect intermittent failures."""
from pathlib import Path
import subprocess
import sys

exe = str(Path(sys.argv[1] if len(sys.argv) > 1 else "build/ach_tests.exe").resolve())
logs = []
for i in range(50):
    result = subprocess.run([exe, "Parallel counters notifications snapshots", "--reporter", "compact"],
                            capture_output=True, text=True)
    logs.append(f"Run {i + 1}, exit={result.returncode}\n{result.stdout}{result.stderr}")
    if result.returncode:
        print(logs[-1])
        Path("output/stress.txt").write_text("\n".join(logs), encoding="utf-8")
        raise SystemExit(1)
Path("output/stress.txt").write_text("\n".join(logs), encoding="utf-8")
print("Parallel scenario: 50 repeated runs passed")
