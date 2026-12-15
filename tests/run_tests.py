#!/usr/bin/env python3
"""Run all tests in tests/basic/ against a target Python interpreter."""

from pathlib import Path
import subprocess
import sys
import time


def main() -> int:
    interpreter = sys.argv[1] if len(sys.argv) > 1 else sys.executable
    test_dir = Path(__file__).resolve().parent / "basic"
    test_files = sorted(test_dir.glob("*.py"))

    if not test_files:
        print(f"No test files found in {test_dir}", file=sys.stderr)
        return 1

    passed = 0
    failed = 0

    for test_file in test_files:
        start = time.perf_counter()
        proc = subprocess.run(
            [interpreter, str(test_file)],
            capture_output=True,
            text=True,
        )
        elapsed_ms = (time.perf_counter() - start) * 1000.0

        if proc.returncode == 0:
            passed += 1
            print(f"PASS  {test_file.name} ({elapsed_ms:.1f} ms)")
        else:
            failed += 1
            print(f"FAIL  {test_file.name} ({elapsed_ms:.1f} ms, exit={proc.returncode})")
            if proc.stderr:
                print(proc.stderr.rstrip(), file=sys.stderr)

    print(f"\nSummary: {passed} passed, {failed} failed ({len(test_files)} total)")
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
