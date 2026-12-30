#!/usr/bin/env python3
"""Run benchmarks/lob.py across multiple seeds on CPython and CPPython, checking output parity & timing."""

import argparse
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile
import time


def extract_result(stdout: str) -> str:
    for line in stdout.splitlines():
        if line.startswith("LOB_RESULT "):
            return line.strip()
    return ""


def run_once(interpreter: str, script_path: Path) -> tuple[int, float, str, str]:
    start = time.perf_counter()
    proc = subprocess.run(shlex.split(interpreter) + [str(script_path)], capture_output=True, text=True)
    elapsed_ms = (time.perf_counter() - start) * 1000.0
    return proc.returncode, elapsed_ms, proc.stdout, proc.stderr


def main() -> int:
    parser = argparse.ArgumentParser(description="Benchmark & verify LOB across seeds.")
    parser.add_argument("--seeds", type=int, nargs="+", default=[42, 1337, 99999])
    parser.add_argument("--events", type=int, default=20000)
    parser.add_argument("--python", default=sys.executable, help="Reference CPython interpreter")
    parser.add_argument("--cppython", default="./build/cppython", help="CPPython binary")
    parser.add_argument("--cpython-only", action="store_true", help="Only run on reference Python")
    args = parser.parse_args()

    lob_path = Path(__file__).resolve().parent / "lob.py"
    lines = lob_path.read_text().splitlines(keepends=True)
    if not lines or not lines[0].startswith("SEED = "):
        print(f"Expected first line of {lob_path} to start with 'SEED = '", file=sys.stderr)
        return 1

    all_ok = True
    with tempfile.TemporaryDirectory() as tmpdir:
        tmp_script = Path(tmpdir) / "lob_run.py"

        for seed in args.seeds:
            patched = list(lines)
            patched[0] = f"SEED = {seed}\n"
            if len(patched) > 1 and patched[1].startswith("NUM_EVENTS = "):
                patched[1] = f"NUM_EVENTS = {args.events}\n"
            tmp_script.write_text("".join(patched))

            py_rc, py_ms, py_out, py_err = run_once(args.python, tmp_script)
            py_res = extract_result(py_out)
            if py_rc != 0 or not py_res:
                print(f"FAIL  seed={seed}  CPython error (exit={py_rc})")
                if py_err:
                    print(py_err.rstrip(), file=sys.stderr)
                all_ok = False
                continue

            if args.cpython_only:
                print(f"PASS  seed={seed:<6}  CPython={py_ms:7.1f} ms  | {py_res}")
                continue

            cpp_rc, cpp_ms, cpp_out, cpp_err = run_once(args.cppython, tmp_script)
            cpp_res = extract_result(cpp_out)
            if cpp_rc != 0:
                print(f"FAIL  seed={seed:<6}  CPPython exit={cpp_rc}")
                if cpp_err:
                    print(cpp_err.rstrip(), file=sys.stderr)
                all_ok = False
                continue

            if cpp_res != py_res:
                print(f"FAIL  seed={seed:<6}  MISMATCH!")
                print(f"  CPython : {py_res}")
                print(f"  CPPython: {cpp_res}")
                all_ok = False
                continue

            ratio = cpp_ms / py_ms if py_ms > 0 else 0.0
            print(
                f"PASS  seed={seed:<6}  CPython={py_ms:7.1f} ms  "
                f"CPPython={cpp_ms:7.1f} ms  ({ratio:.2f}x)  | {cpp_res}"
            )

    return 0 if all_ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
