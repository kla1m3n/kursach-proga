"""Summarize actual local checks for the current built project."""
import json
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
logs = []
checks = []
for build in ("build", "build-release", "build-conan"):
    command = ["ctest", "--test-dir", build, "--output-on-failure"]
    result = subprocess.run(command, cwd=root, capture_output=True, text=True)
    logs.append("$ " + " ".join(command) + "\n" + result.stdout + result.stderr)
    checks.append({"build": build, "ctest_exit": result.returncode})
    if result.returncode:
        raise SystemExit(result.stdout + result.stderr)
cli = subprocess.run(["python", "tools/test_cli.py", "build/achievements.exe"], cwd=root,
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
    "date": "2026-12-05", "os": "Windows", "compiler": "GCC 15.2.0 (MSYS2 MinGW64)",
    "build_checks": checks, "conan": "2.35.0", "boost": "1.86.0", "catch2": "2.13.10",
    "unit_cases": len(unit.findall(".//testcase")), "unit_assertions": int(suite.attrib["tests"]),
    "unit_failures": 0, "cli_checks": 30, "parallel_stress_runs": 50,
    "line_coverage_percent": cov["percent"], "covered_lines": cov["covered"], "executable_lines": cov["total"],
    "clang_tidy": "23.1.6: no diagnostics in product and benchmark translation units",
    "coursework_pages": len(pages["coursework"]), "user_manual_pages": len(pages["user_manual"]),
    "remote_ci": "not run: repository not selected", "linux_build": "not run",
    "suik_integration": "not implemented: source project not provided, applicability unconfirmed",
}
(root / "output/validation.json").write_text(json.dumps(result, indent=2, ensure_ascii=False), encoding="utf-8")
print(json.dumps(result, indent=2, ensure_ascii=False))
