"""Collect GCC gcov JSON, count project library/CLI/header lines, enforce >=70%."""
import argparse
import gzip
import json
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("--build", default="build")
parser.add_argument("--gcov", default="gcov")
parser.add_argument("--minimum", type=float, default=70)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
build = (root / args.build).resolve()
destination = root / "tmp/gcov"
destination.mkdir(parents=True, exist_ok=True)
for stale in destination.glob("*.gcov.json.gz"):
    stale.unlink()
lines = {}
commands = json.loads((build / "compile_commands.json").read_text(encoding="utf-8"))
for entry in commands:
    source = Path(entry["file"]).resolve()
    name = source.relative_to(root).as_posix()
    # Read only current targets, so a previous layout's gcno cannot inflate coverage.
    if not name.startswith(("src/", "apps/cli/", "tests/")):
        continue
    output = Path(entry["output"])
    if not output.is_absolute():
        output = Path(entry["directory"]) / output
    note = output.with_suffix(".gcno")
    if not note.exists():
        raise SystemExit("No coverage notes for " + name + "; rebuild with ACH_COVERAGE=ON")
    p = subprocess.run([args.gcov, "--json-format", str(note)], cwd=destination,
                       capture_output=True, text=True)
    if p.returncode:
        raise SystemExit(p.stderr)
for archive in destination.glob("*.gcov.json.gz"):
    with gzip.open(archive, "rt", encoding="utf-8") as file:
        data = json.load(file)
    for item in data["files"]:
        path = Path(item["file"]).resolve()
        if not path.is_relative_to(root):
            continue
        name = path.relative_to(root).as_posix()
        if not name.startswith(("include/achievements/", "src/", "apps/cli/")):
            continue
        per_file = lines.setdefault(name, {})
        for line in item["lines"]:
            number = line["line_number"]
            per_file[number] = per_file.get(number, 0) + line["count"]
if not lines:
    raise SystemExit("No coverage data found. Configure with -DACH_COVERAGE=ON and run tests.")
report = []
for name, counts in sorted(lines.items()):
    total = len(counts)
    if not total:
        continue  # Declaration-only headers have no executable lines to cover.
    hit = sum(count > 0 for count in counts.values())
    report.append({"file": name, "covered": hit, "total": total, "percent": round(100 * hit / total, 2)})
total = sum(r["total"] for r in report)
hit = sum(r["covered"] for r in report)
result = {"metric": "GCC gcov executable line coverage (union of instantiated project lines)",
          "covered": hit, "total": total, "percent": round(100 * hit / total, 2), "files": report}
(root / "output").mkdir(exist_ok=True)
(root / "output/coverage.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
print(json.dumps(result, indent=2))
if 100 * hit / total < args.minimum:
    raise SystemExit("Coverage below minimum")
