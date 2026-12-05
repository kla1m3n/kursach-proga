"""Record the completed, reviewable modules as thematic commits in a NEW local Git repo.

No empty commits, modified dates, or fictional development chronology is generated.
Run once only, after building and checking the project. Existing repos are refused.
"""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
if (root / ".git").exists():
    raise SystemExit("Repository already exists; use normal git add / git commit instead")

def git(*args):
    subprocess.run(["git", *args], cwd=root, check=True)

commits = [
    ("Initialize coursework licensing and ignored build artifacts", ["LICENSE", ".gitignore"]),
    ("Define constexpr criteria and compile-time catalog checks", ["include/achievements/rules.hpp"]),
    ("Implement allocator-aware dynamic array with ownership semantics", ["include/achievements/vector.hpp"]),
    ("Implement linked list with bidirectional iteration", ["include/achievements/list.hpp"]),
    ("Add pool and arena resources with allocator adapter", ["include/achievements/memory.hpp"]),
    ("Implement educational unique shared and weak ownership", ["include/achievements/pointers.hpp"]),
    ("Define achievement model and PIMPL public API", ["include/achievements/manager.hpp"]),
    ("Implement concurrent events and validated JSON persistence", ["src/manager.cpp"]),
    ("Add persistent command line and interactive shell", ["src/main.cpp"]),
    ("Instrument ordinary heap allocations for benchmarks", ["benchmarks/allocation_counter.hpp", "benchmarks/allocation_counter.cpp"]),
    ("Compare containers allocators and event thread counts", ["benchmarks/benchmark.cpp"]),
    ("Configure CMake library application tests and coverage", ["CMakeLists.txt"]),
    ("Pin Conan dependencies and generated CMake toolchain", ["conanfile.py", "conan.lock"]),
    ("Set consistent LLVM-based source formatting", [".clang-format"]),
    ("Enable focused static analysis checks", [".clang-tidy"]),
    ("Download verified official headers for offline builds", ["tools/bootstrap.py"]),
    ("Add Catch2 test entry point and dependency include adapter", ["tests/test_main.cpp", "tests/catch_include.hpp"]),
    ("Test event thresholds concurrent unlocks and invalid JSON", ["tests/test_manager.cpp"]),
    ("Test container exceptions allocation and pointer lifetime", ["tests/test_support.cpp"]),
    ("Exercise command line persistence and error recovery", ["tools/test_cli.py"]),
    ("Measure executable line coverage and enforce minimum", ["tools/coverage.py"]),
    ("Repeat concurrency checks to detect intermittent failures", ["tools/stress.py"]),
    ("Demonstrate readable constraints failure for invalid rule", ["docs/concept_error.cpp", "output/concept-error.txt"]),
    ("Prepare Windows Linux CI and clang-tidy jobs", [".github/workflows/ci.yml"]),
    ("Map assignment requirements to implementation evidence", ["docs/requirements.tsv"]),
    ("Explain code and prepare a student defense walkthrough", ["docs/defense.txt", "docs/next_steps.txt"]),
    ("Write coursework and user manual content", ["tools/report_content.py"]),
    ("Build and visually audit paginated course documents", ["tools/build_documents.py", "tools/verify_documents.py", "tools/summarize.py", "tools/record_history.py"]),
    ("Record measured tests coverage benchmark and final documents", ["output"]),
    ("Document builds usage project structure and remaining submission steps", ["README.md"]),
]
git("init", "-b", "main")
for message, files in commits:
    git("add", "--", *files)
    git("commit", "-m", message)
git("rev-list", "--count", "HEAD")
git("status", "--short")
