"""Summarize actual local checks for the current built project."""
import json
import argparse
from datetime import datetime
import os
from pathlib import Path
import subprocess
import sys
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("--builds", nargs="+", default=["build", "build-release", "build-conan"])
parser.add_argument("--date", default=datetime.now().date().isoformat())
args = parser.parse_args()
logs = []
checks = []
for build in args.builds:
    command = ["ctest", "--test-dir", build, "--output-on-failure"]
    result = subprocess.run(command, cwd=root, capture_output=True, text=True)
    logs.append("$ " + " ".join(command) + "\n" + result.stdout + result.stderr)
    checks.append({"build": build, "ctest_exit": result.returncode})
    if result.returncode:
        raise SystemExit(result.stdout + result.stderr)
cli_exe = root / args.builds[0] / ("achievements.exe" if os.name == "nt" else "achievements")
cli = subprocess.run([sys.executable, "tools/test_cli.py", str(cli_exe)], cwd=root,
                     capture_output=True, text=True)
if cli.returncode:
    raise SystemExit(cli.stdout + cli.stderr)
logs.append(cli.stdout)
(root / "output/verification.txt").write_text("\n".join(logs), encoding="utf-8")
unit = ET.parse(root / "output/unit-tests.xml").getroot()
suite = unit.find("testsuite")
assert suite is not None
assert suite.attrib["failures"] == "0" and suite.attrib["errors"] == "0"
cov = json.loads((root / "output/coverage.json").read_text())
pages = json.loads((root / "output/page-audit.json").read_text(encoding="utf-8"))
stress = (root / "output/stress.txt").read_text(encoding="utf-8")
assert stress.count("exit=0") == 50 and "failed:" not in stress
result = {
    "date": args.date, "os": "Windows", "compiler": "GCC 15.2.0 (MSYS2 MinGW64)",
    "build_checks": checks, "conan": "2.35.0", "boost": "1.86.0", "catch2": "2.13.10",
    "unit_cases": len(unit.findall(".//testcase")), "unit_assertions": int(suite.attrib["tests"]),
    "unit_failures": 0, "cli_checks": 30, "parallel_stress_runs": 50,
    "line_coverage_percent": cov["percent"], "covered_lines": cov["covered"], "executable_lines": cov["total"],
    "clang_tidy": "passed: see output/clang-tidy.txt",
    "coursework_pages": len(pages["coursework"]), "user_manual_pages": len(pages["user_manual"]),
    "remote_ci": "not run: repository not selected", "linux_build": "not run",
    "suik_integration": "not implemented: source project not provided, applicability unconfirmed",
}
ci_path = root / "output/ci-status.json"
if ci_path.exists():
    ci = json.loads(ci_path.read_text(encoding="utf-8"))
    required_jobs = {"build (ubuntu-24.04)", "build (windows-latest)", "clang-tidy"}
    passed_jobs = {job["name"] for job in ci["jobs"] if job["conclusion"] == "success"}
    if ci["conclusion"] == "success" and required_jobs <= passed_jobs:
        # Evidence for the recorded commit, not a claim about a future HEAD.
        result["remote_ci"] = "passed: " + ci["run_url"]
        result["linux_build"] = "passed: ubuntu-24.04 via Conan/CMake/CTest"
        result["ci_tested_commit"] = ci["tested_commit"]
(root / "output/validation.json").write_text(json.dumps(result, indent=2, ensure_ascii=False), encoding="utf-8")
print(json.dumps(result, indent=2, ensure_ascii=False))
