# CPPython — Benchmark Log

Tracking end-to-end performance against CPython as runtime and compiler optimizations from [skill.md](skill.md) are implemented.

## Environment & Workload
- **CPU:** Intel Core i7-7700 @ 3.60 GHz
- **Compiler:** `g++` 15.2.0 (Ubuntu 15.2.0-16ubuntu1), C++20 (`-Wall -Wextra`)
- **Reference Interpreter:** CPython 3.15.3 (`~/miniconda3/envs/py315/bin/python`, conda-forge PGO+LTO+`mimalloc`, `--enable-experimental-jit=yes-off`; early M0/M1 runs also noted against system CPython 3.14.4)
- **Benchmark:** `benchmarks/lob.py` (default `NUM_EVENTS = 50000`, seeds `42`, `1337`, `99999`; M0 and early M1 used `20000`)
  - Hybrid Limit Order Book: doubly-linked `Order` queues per `PriceLevel`, 64-tick flat array near touch + `dict`/binary-heap for deeper levels, `dict` `order_id -> Order` with lazy cancellation + periodic cleanup every 256 cancels, `SFC32` PRNG, and full invariant + deterministic `LOB_RESULT` checksum parity check against CPython.
- **Harness:** `python3 benchmarks/run_lob.py --python ~/miniconda3/envs/py315/bin/python --cppython ./build-release/cppython --events 50000`

---

## Summary Table

| Milestone | Date | Build | LOB CPPython | Reference CPython | Ratio (CPPython / CPython) | Key Change |
| :--- | :--- | :--- | ---: | ---: | ---: | :--- |
| **M0 — Initial Bring-up** | 2026-12-29 | Debug (`-O0 -g`) | ~4,199 ms (20k) | ~105 ms (3.14.4) | **~39.9×** | First full LOB bit-for-bit match on naive IR VM |
| **M1 — Release Build** | 2026-12-30 | Release (`-O3 -DNDEBUG`) | ~700–900 ms (20k) | ~120–240 ms (3.14.4) | **~3.7×–6.7×** | Switched CMake to Release (`-O3`), zero VM code changes |
| **M1 — Release Baseline (3.15)** | 2026-12-30 | Release (`-O3 -DNDEBUG`) | ~1,400 ms (50k) | ~302 ms (3.15.3) | **~4.68×** | Official 50k-event baseline vs CPython 3.15.3 (`-O3`, naive IR VM) |
| **M2 — Bytecode + Flat Stack (`--fast`)** | 2026-12-30 | Release (`-O3 -DNDEBUG`) | ~404 ms (50k) | ~257 ms (3.15.3) | **~1.57×** | 8-byte `ByteProgram` (`LOAD_FAST`/`LOAD_GLOBAL`/`LOAD_CONST`) + unified flat `value_stack_` frames (no per-call `Env*`) |
| **M3 — Inline Int-Int Fast Paths** | 2026-12-31 | Release (`-O3 -DNDEBUG`) | ~475 ms (50k) | ~307 ms (3.15.3) | **~1.56×** | Inlined int-int fast paths for arithmetic/bitwise/compare ops + removed `byte_op_to_ir_op`; `gprof` confirms 18.5M calls eliminated (`-O3` already inlined most of it) |
| **M4 — Shapes + Inline Caches** | 2026-12-31 | Release (`-O3 -DNDEBUG`) | ~258 ms (50k) | ~254 ms (3.15.3) | **~1.01×** | Hidden classes (`Shape` transition tree + flat `slots`) + per-site `AttrCache` for `LoadAttr`/`StoreAttr` (eliminated 99.4% of `unordered_map` lookups) |
| **M5 — Computed-Goto + Register Hoisting** | 2027-01-01 | Release (`-O3 -DNDEBUG`) | ~189 ms (50k) | ~235 ms (3.15.3) | **~0.81×** | Labels-as-values `dispatch_table[]` + hoisted `bfn`/`code`/`ip`/`base` locals + `ByteOp::Halt` (**first sub-1.0× milestone — ~1.24× faster than CPython 3.15.3!**) |

---

## Detailed Milestones

### Milestone 0 — Initial Bring-up (Debug `-O0`, ~40× CPython)
- **Date:** 2026-12-29 (working tree on top of `b48b09d`)
- **Build:** `build/` (`CMAKE_BUILD_TYPE=Debug`, `-g`, no optimization)
- **Tests passing:** `01_arithmetic` through `06_classes` (6/7 basic tests) + `benchmarks/lob.py` bit-for-bit parity on all 3 seeds.
- **Results (`python3 benchmarks/run_lob.py`):**

| Seed | CPython 3.14.4 | CPPython (Debug) | Ratio | Checksum (`LOB_RESULT`) |
| ---: | ---: | ---: | ---: | :--- |
| `42` | 101.2 ms | 3,980.4 ms | 39.34× | `42 4036 67822 747532306 4162 101515 9990 9995` |
| `1337` | 107.7 ms | 4,241.5 ms | 39.37× | `1337 3993 66953 964668679 4236 105469 10027 10031` |
| `99999` | 107.1 ms | 4,376.0 ms | 40.85× | `99999 4019 66376 237021181 4047 101446 9966 9969` |

- **Runtime architecture state at M0:**
  - **Value representation:** 16-byte tagged union `Value` (`None`, `Bool`, `Int`, `Float`, `Obj*`).
  - **IR & dispatch:** Direct execution of `LinearProgram` with ~40-byte `Instruction` (`std::variant<..., std::string, ...>`) in a `switch` loop; string literals allocate a fresh `StringObject` on every execution.
  - **Scopes & calls:** Explicit `CallFrame` stack, but every function/method call heap-allocates a `new Env()` (`std::unordered_map<std::string, Value>`) and every `LoadVar`/`StoreVar` hashes variable names up the `Env* -> parent` chain.
  - **Classes & methods:** C3 MRO on `ClassObject`; per-instance `std::unordered_map<std::string, Value>` for attributes; every method lookup (`self.foo`) allocates a new `BoundMethodObject`; `Op::Call` uses `dynamic_cast`.
  - **Containers:** Custom `ListObject` (~1.125× growth), exact-sized `TupleObject` & `StringObject` (cached `fasthash64`), open-addressing `SetObject`, CPython-style compact+sparse `DictObject` (`int32_t` indices + dense insertion-ordered `DictEntry[]`).
  - **Memory management:** Raw `new` / `std::malloc` (no GC yet).

---

### Milestone 1 — Release Build (`-O3 -DNDEBUG`, ~3.7×–6.7× CPython)
- **Date:** 2026-12-30 (working tree on top of `b48b09d` + zero-cost exception scaffolding)
- **Build:** `build-release/` (`cmake -B build-release -DCMAKE_BUILD_TYPE=Release`, `-O3 -DNDEBUG`)
- **Runtime architecture state:** Identical to M0 (same naive IR VM, heap `Env*`, string-keyed maps, `BoundMethodObject`, `dynamic_cast`, plus zero-cost exception scaffolding), compiler optimization flag only.
- **Results (`python3 benchmarks/run_lob.py --cppython ./build-release/cppython` vs CPython 3.14.4, 20k events):**
  - **Run 1:**
    - `seed=42`: CPython `122.6 ms` | CPPython `817.8 ms` (`6.67×`)
    - `seed=1337`: CPython `245.9 ms` | CPPython `786.0 ms` (`3.20×`)
    - `seed=99999`: CPython `120.4 ms` | CPPython `471.4 ms` (`3.92×`)
  - **Run 2:**
    - `seed=42`: CPython `237.5 ms` | CPPython `888.7 ms` (`3.74×`)
    - `seed=1337`: CPython `199.1 ms` | CPPython `898.4 ms` (`4.51×`)
    - `seed=99999`: CPython `310.3 ms` | CPPython `905.1 ms` (`2.92×`)
  - *(Note: all 3 seeds matched CPython's `LOB_RESULT` checksums identically; host CPU load caused some run-to-run wall-clock variance, so future milestones should also compare on larger `--events 50000` runs or multi-run medians.)*

- **Official 50k-event baseline vs CPython 3.15.3 (`~/miniconda3/envs/py315/bin/python`, `--events 50000`):**

| Seed | CPython 3.15.3 | CPPython (Release) | Ratio | Checksum (`LOB_RESULT`) |
| ---: | ---: | ---: | ---: | :--- |
| `42` | 258.3 ms | 1,231.4 ms | 4.77× | `42 10061 167760 975204101 10498 258633 9981 9991` |
| `1337` | 268.2 ms | 1,310.8 ms | 4.89× | `1337 10218 170807 721028149 10399 257083 10030 10037` |
| `99999` | 378.4 ms | 1,656.5 ms | 4.38× | `99999 10329 171988 717339183 10211 253096 9986 9992` |

  - **Mean:** CPython 3.15.3 `~301.6 ms` | CPPython Release `~1,399.6 ms` | **Ratio `~4.68×`** (`4.38×–4.89×`).
  - *(All 3 seeds matched CPython 3.15.3 bit-for-bit.)*

---

### Milestone 2 — Bytecode Compiler + Flat Stack (`--fast`, ~1.57× CPython 3.15.3)
- **Date:** 2026-12-30
- **Build:** `build-release/` (`-O3 -DNDEBUG`)
- **Command:** `python3 benchmarks/run_lob.py --python ~/miniconda3/envs/py315/bin/python --cppython "./build-release/cppython --fast" --events 50000`
- **Results (50k events vs CPython 3.15.3):**

| Seed | CPython 3.15.3 | CPPython `--fast` (Release) | Ratio | Checksum (`LOB_RESULT`) |
| ---: | ---: | ---: | ---: | :--- |
| `42` | 283.9 ms | 391.3 ms | 1.38× | `42 10061 167760 975204101 10498 258633 9981 9991` |
| `1337` | 247.7 ms | 417.9 ms | 1.69× | `1337 10218 170807 721028149 10399 257083 10030 10037` |
| `99999` | 240.0 ms | 401.8 ms | 1.67× | `99999 10329 171988 717339183 10211 253096 9986 9992` |

  - **Mean:** CPython 3.15.3 `~257.2 ms` | CPPython `--fast` `~403.7 ms` | **Ratio `~1.57×`** (`1.38×–1.69×`) — **~3.47× speedup** over M1 (`~1,399.6 ms`).
  - *(All 3 seeds matched CPython 3.15.3 bit-for-bit.)*
- **What changed:**
  - `LinearProgram → ByteProgram` compiler (`compiler/bytecode/`) emitting compact 8-byte `ByteInst` (`ByteOp` + `uint32_t arg`).
  - Per-function constant pool with pre-allocated `StringObject`s (`LoadConst`) and interned attribute/class-var name tables.
  - Slot-indexed `LoadFast` / `StoreFast` directly in the unified `value_stack_` frame (`frame.base + slot`) — zero heap `Env*` allocations per call and zero string-keyed local lookups.
  - Flat module `globals` vector (`LoadGlobal` / `StoreGlobal`).
  - Zero-copy `BoundMethod` and `__init__` dispatch (overwrite `value_stack_[callee_idx]` with `self`), plus `ObjectType` switch instead of `dynamic_cast`.
- **Parity caveats:** No GC/refcounting yet, and closures (`CellObject`/`LoadDeref`) and zero-cost exceptions (`Raise`/`MatchException`) are not yet wired into `ByteProgram` — though neither exceptions nor closures add happy-path overhead on `lob.py`.

---

### Milestone 3 — Inline Int-Int Fast Paths (v3, ~1.56× CPython 3.15.3)
- **Date:** 2026-12-31
- **Build:** `build-release/` (`-O3 -DNDEBUG`)
- **Command:** `python3 benchmarks/run_lob.py --python ~/miniconda3/envs/py315/bin/python --cppython "./build-release/cppython --fast" --events 50000`
- **Results (50k events vs CPython 3.15.3):**

| Seed | CPython 3.15.3 | CPPython `--fast` (Release) | Ratio | Checksum (`LOB_RESULT`) |
| ---: | ---: | ---: | ---: | :--- |
| `42` | 261.7 ms | 428.3 ms | 1.64× | `42 10061 167760 975204101 10498 258633 9981 9991` |
| `1337` | 358.4 ms | 531.6 ms | 1.48× | `1337 10218 170807 721028149 10399 257083 10030 10037` |
| `99999` | 300.3 ms | 464.3 ms | 1.55× | `99999 10329 171988 717339183 10211 253096 9986 9992` |

  - **Mean:** CPython 3.15.3 `~306.8 ms` | CPPython `--fast` `~474.7 ms` | **Ratio `~1.56×`** (`1.48×–1.64×`), essentially unchanged from M2's `~1.57×`.
  - *(All 3 seeds matched CPython 3.15.3 bit-for-bit.)*
- **What changed:**
  - Replaced shared binary/comparison cases in `Executor::execute(const ByteProgram&)` with per-opcode in-place `Value& lhs` int-int fast paths (`+`, `-`, `*`, `//`, `%`, `&`, `|`, `^`, `<<`, `>>`, `<`, `<=`, `>`, `>=`, `==`, `!=`).
  - Removed `byte_op_to_ir_op` and the redundant early `lhs.is_int() && rhs.is_int()` check from `exec_binary_numeric`.
- **Profiling takeaway (`gprof`, `-O2 -g -pg`, 200k events, 1.39s total):**
  - `exec_binary_numeric` (18.51M calls), `int_op` (18.51M calls), and `values_equal` (1.57M calls) completely disappeared from the flat profile.
  - `-O3` barely moved because GCC had already inlined much of `exec_binary_numeric`/`int_op` in Release, whereas `-pg` inflated call overhead.
  - The clear remaining non-dispatch bottleneck is **attribute lookup & mutation (~23.7% / 0.33s)**: 22.81M `unordered_map::find`, 19.43M `InstanceObject::get_attr`, 5.76M `operator[]`, and 1.00M `_M_insert_unique_node`.

---

### Milestone 4 — Shapes (Hidden Classes) + Inline Caches (v4, ~1.01× CPython 3.15.3)
- **Date:** 2026-12-31
- **Build:** `build-release/` (`-O3 -DNDEBUG`)
- **Command:** `python3 benchmarks/run_lob.py --python ~/miniconda3/envs/py315/bin/python --cppython "./build-release/cppython --fast" --events 50000`
- **Results (50k events vs CPython 3.15.3):**

| Seed | CPython 3.15.3 | CPPython `--fast` (Release) | Ratio | Checksum (`LOB_RESULT`) |
| ---: | ---: | ---: | ---: | :--- |
| `42` | 261.5 ms | 260.7 ms | 1.00× | `42 10061 167760 975204101 10498 258633 9981 9991` |
| `1337` | 252.7 ms | 255.8 ms | 1.01× | `1337 10218 170807 721028149 10399 257083 10030 10037` |
| `99999` | 248.2 ms | 257.5 ms | 1.04× | `99999 10329 171988 717339183 10211 253096 9986 9992` |

  - **Mean:** CPython 3.15.3 `~254.1 ms` | CPPython `--fast` `~258.0 ms` | **Ratio `~1.01×`** (`1.00×–1.04×`) — **~1.56× speedup** over M2/M3 (`~404–475 ms`) and **~5.4×** over M1 (`~1,400 ms`), matching/edging out CPython 3.15.3 on seed `42`!
  - *(All 3 seeds matched CPython 3.15.3 bit-for-bit.)*
- **What changed:**
  - Per-class `Shape` transition tree (`attr_slots`, `transitions`, `num_slots`) replacing per-instance `std::unordered_map<std::string, Value>` with `Shape*` + flat `std::vector<Value> slots`.
  - Per-instruction-site `AttrCache` (`InstanceSlot`, `Transition`, `ClassMethod`, `ClassValue`) stored in `ByteFunction::attr_caches` (`ByteInst` stays 8 bytes), with global `g_class_version` invalidation on class mutations.
- **Profiling takeaway (`gprof`, `-O2 -g -pg`, 200k events):**
  - Total profiled time dropped from **`1.39s` → `0.84s`**.
  - `InstanceObject::get_attr`: **19.43M → 0 calls**
  - `InstanceObject::set_attr`: **5.76M → 0 calls**
  - `unordered_map::find`: **22.81M → 131k calls** (**99.4% eliminated**; the remaining 131k is `cls_obj->lookup_attr("__init__")`).
  - `Executor::execute` self is now **`79.8%` (`0.67s / 0.84s`)**.

---

### Milestone 5 — Computed-Goto Dispatch + Register Hoisting (v5, ~0.81× CPython 3.15.3)
- **Date:** 2027-01-01
- **Build:** `build-release/` (`-O3 -DNDEBUG`, no LTO/PGO)
- **Command:** `python3 benchmarks/run_lob.py --python ~/miniconda3/envs/py315/bin/python --cppython "./build-release/cppython --fast" --events 50000`
- **Results (50k events vs CPython 3.15.3):**

| Seed | CPython 3.15.3 | CPPython `--fast` (Release) | Ratio | Checksum (`LOB_RESULT`) |
| ---: | ---: | ---: | ---: | :--- |
| `42` | 232.8 ms | 183.5 ms | 0.79× | `42 10061 167760 975204101 10498 258633 9981 9991` |
| `1337` | 238.7 ms | 193.8 ms | 0.81× | `1337 10218 170807 721028149 10399 257083 10030 10037` |
| `99999` | 233.0 ms | 190.0 ms | 0.82× | `99999 10329 171988 717339183 10211 253096 9986 9992` |

  - **Mean:** CPython 3.15.3 `~234.8 ms` | CPPython `--fast` `~189.1 ms` | **Ratio `~0.81×`** (`0.79×–0.82×`) — **~1.24× faster than PGO+LTO CPython 3.15.3**, **~1.36× faster** than M4 (`~258 ms`), and **~7.4× faster** than M1 (`~1,400 ms`).
  - *(All 3 seeds matched CPython 3.15.3 bit-for-bit.)*
- **What changed:**
  - Added `ByteOp::Halt` and `ByteOp::Count` sentinel (`<module>` ends with `Halt`, removing per-instruction `while (!call_stack_.empty())` and `ip >= code.size()` checks).
  - Hoisted `bfn`, `code`, `ip`, and `base` into local variables (CPU registers), synced only on `Call`, `BuildClass`, and `Return`.
  - Replaced `switch (inst.op)` with GCC labels-as-values `dispatch_table[]` + `DISPATCH()` macro, giving each opcode its own indirect jump and CPU branch-predictor slot.
- **Profiling takeaway (`gprof`, `-O2 -g -pg`, 200k events):**
  - Total profiled time dropped from **`0.84s` → `0.65s`** (`-23%`).
  - `Executor::execute` self dropped from **`0.67s` → `0.56s`** (`86.2%`).
  - `is_truthy`: **`15.8M` → `8.9M`** calls; `vector::push_back`: **`7.0M` → `1.0M`** calls.
