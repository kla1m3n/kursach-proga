"""Integration tests use a private temporary directory and the actual CLI binary."""
from pathlib import Path
import subprocess
import sys
import tempfile

exe = str(Path(sys.argv[1]).resolve())
checks = 0
with tempfile.TemporaryDirectory(prefix="ach_cli_") as directory:
    def run(*args, ok=True, contains="", input=None):
        global checks
        p = subprocess.run([exe, *args], cwd=directory, input=input, text=True, capture_output=True)
        assert (p.returncode == 0) == ok, (args, p.stdout, p.stderr)
        assert contains in p.stdout + p.stderr, (args, p.stdout, p.stderr)
        checks += 1
        return p.stdout
    run(contains="Achievements manager")
    run("--help", contains="event kill")
    run("help", contains="event kill")
    run("--state", ok=False)
    run("reset", contains="State reset")
    run("event", "kill", "99", contains="first_kill")
    run("event", "kill", contains="killer_100")
    assert "Unlocked:" not in run("event", "kill")
    run("event", "complete", "120", contains="speedrunner")
    run("list", contains="kills=101 best_seconds=120")
    run("save", "copy.json", contains="State saved")
    run("reset")
    run("load", "copy.json", contains="State loaded")
    run("list", contains="kills=101")
    run("event", "kill", "0", ok=False)
    run("event", "kill", "-1", ok=False)
    run("event", "kill", "1x", ok=False)
    run("event", "kill", "99999999999999999999999999", ok=False)
    run("event", "complete", ok=False)
    run("event", "unknown", ok=False)
    run("unknown", ok=False)
    run("load", "missing.json", ok=False)
    run("save", "missing/dir/state.json", ok=False)
    run("--state", "other.json", "event", "kill", contains="first_kill")
    run("--state", "other.json", "list", contains="kills=1")
    run("shell", input="\nhelp\nlist\nevent kill 0\nevent kill\nquit\n", contains="Error:")
    Path(directory, "state.json").write_text("{", encoding="utf-8")
    run("list", ok=False)
    run("load", "copy.json")
    run("list", contains="kills=101")
    Path(directory, "state.json").write_text("{", encoding="utf-8")
    run("reset")
print(f"CLI: {checks} checks passed")
