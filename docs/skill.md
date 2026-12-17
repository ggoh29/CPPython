# CPPython — Planned Macro Improvements & Memory Experiments

A living roadmap of architectural choices, memory-management experiments, and performance improvements over CPython 3.15 to implement and benchmark as the runtime matures.

---

## 1. Value Representation
- **Unboxed scalars via `Value` (`objects/value.hpp`)**:
  - Keep `int`, `float`, `bool`, and `None` unboxed inside `Value` instead of heap-allocating `PyLongObject`/`PyFloatObject` on every arithmetic op or loop counter.
  - **Phase A (bring-up):** 16-byte tagged union (`tag` + `union { int64_t; double; bool; Object*; }`) for full 64-bit signed integers and clean debugging.
  - **Phase B (NaN-boxing experiment):** Swap `Value` internals to a single 8-byte NaN-boxed `uint64_t` (halving stack, `list`, `dict`, and instance-slot memory footprint for better cache locality). *Tradeoff to remember:* quiet NaN payload gives ~48-bit inline signed ints unless larger ints spill to a heap object.
- **Immutability split**: Keep `int`, `float`, `bool`, `None`, `str`, and `tuple` immutable (safe for hash caching, interning, constant folding, and zero write-barrier overhead); keep `list`, `dict`, `set`, and class instances mutable.
- **Immortal object cache (optional)**: Skip for v1; optionally benchmark immortalization/freelists later if comparing against CPython 3.12+ immortal objects.
- **Big ints**: Out of scope for v1 (64-bit signed ints only).

---

## 2. Memory Management & Generational GC
Benchmarking a **2-generation tracing GC** head-to-head against CPython 3.15's reference counting + cyclic GC + `mimalloc`:
- **Minor heap (Nursery):**
  - Contiguous arena with **bump-pointer allocation** (`ptr += size`).
  - Minor collection via **Cheney copying** (evacuate live young objects to the major heap, update forwarding pointers, reset nursery in $O(\text{survivors})$).
  - Configurable nursery size for pause-time vs. promotion-rate experiments.
- **Write barriers & Remembered set:**
  - Whenever an old container/instance stores a pointer to a young `Object*` (`list[i] = x`, `dict[k] = v`, `obj.attr = x`), record the old container (or dirty card) so minor GC avoids scanning the entire major heap.
- **Major heap:**
  - Mark-Sweep (or Mark-Compact) with optional size-class freelists / slabs later.
- **Explicit GC roots & safepoints:**
  - Trace VM `value_stack_`, `call_stack_` frames, globals (`symbol_table_`), interned string table, and temporary C++ runtime `Handle` roots.
- **GC & memory telemetry (for CPython 3.15 comparisons):**
  - Track allocation count, bytes allocated, minor/major GC count, promotion rate, pause times (p50/p99), and peak RSS.

---

## 3. Containers & Configurable Knobs
Design containers with swappable policies so memory and latency tradeoffs can be benchmarked directly:
- **`list` growth & shrink policies:**
  - Compare CPython's `n + (n >> 3) + (n < 9 ? 3 : 6)` (~1.125×) vs. `1.5×` vs. `2.0×`, plus shrink thresholds on `pop()` / slicing.
- **`dict` hashing & layout:**
  - **No SipHash:** Use fast non-crypto hashes (`splitmix64` for ints, `wyhash` / `FNV-1a` for strings) + cached string/tuple hashes.
  - **Table layout comparison:** Classic flat open-addressing (with tombstones) vs. CPython's **compact dict** (sparse index table of `int8`/`int16`/`int32` + dense `entries[]` array).
  - **Churn & tombstone policy:** Tune resize triggers (`used` vs. `filled` / tombstone ratio) specifically for workloads with heavy insert/delete churn.
- **`set`:** Open-addressing hash table without values or insertion-order overhead.

---

## 4. Classes & Instance Memory Layout
- **C3 MRO:** Standard Python multiple-inheritance linearization for method/attribute resolution.
- **Instance attribute storage experiment:**
  - Baseline: per-instance `dict`.
  - Optimization: **key-sharing / hidden classes (shapes)** or `__slots__`-style flat `Value[]` arrays per instance, avoiding a heap-allocated `dict` for every small node (huge memory win on Treap nodes and LOB orders).

---

## 5. Compiler & VM Optimizations
- **Pipeline:** `AST` → readable `LinearProgram` IR → compact **bytecode** (constant pool + integer `LOAD_FAST`/`LOAD_GLOBAL` slots + relative jump offsets).
- **String interning:** Intern identifier/attribute names at compile time (and small strings at runtime) for $O(1)$ pointer-equality comparison and precomputed hashes.
- **Constant folding:** Fold constant arithmetic/unary/boolean expressions and constant tuples during AST → IR/bytecode lowering.
- **Fast VM dispatch:** Explicit `CallFrame` stack (no C++ call-stack recursion per Python call), computed-goto dispatch (`&&op` in GCC/Clang), and **exact-type fast paths** (e.g., inline `int + int` / `int < int` while preserving Python's strong dynamic duck typing).
- **Zero-cost exceptions:** Exception handler table per function (`[start_ip, end_ip) -> handler_ip`) rather than pushing/popping try blocks at runtime.
- **Future `asyncio` / generator hook:** `async`/`await`/`yield` are already reserved in `token.hpp`; because Python calls use an explicit VM `CallFrame` stack, coroutines can later be added as heap-allocated `CoroObj` frames without rewriting normal call dispatch.

---

## 6. Target Benchmarks (vs. CPython 3.15)
1. **Treap:** Heavy allocation of small 4-field tree nodes (`key`, `prio`, `left`, `right`) with pointer rotations and traversal — stresses instance memory layout, nursery allocation speed, and minor GC promotion/copying.
2. **Limit Order Book (LOB):**
   - Doubly-linked list of orders at each price level (frequent pointer rewiring).
   - Flat array for fast insertions near best bid/ask, transitioning into a heap for deeper price levels.
   - `dict` mapping `order_id -> Order` supporting **lazy cancellations** and periodic cleanup — stresses `dict` tombstone/resize behavior, `list` growth, write barriers on old-to-young links, and GC pause behavior.

---

## 7. Out of Scope for v1
- Arbitrary-precision big ints
- Generators and `asyncio` (reserved in lexer for future work)
- Context managers (`with`)
- SipHash / hash-flooding randomization
- Import system across multiple files (single-module scripts first)
