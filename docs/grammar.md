# CPPython Subset Grammar Reference (v1)

A loose, practical grammar for a handwritten lexer + recursive-descent / Pratt parser targeting the CPPython subset. It stays compatible with CPython 3.15 semantics so every test and benchmark runs identically under both interpreters.

---

## 1. Lexer & Indentation Rules

### Indentation (`INDENT` / `DEDENT`)
Maintain an integer stack `indent_stack = [0]` and a `bracket_depth = 0` counter:
1. Ignore blank lines (whitespace-only or `# ...` comments) before calculating indentation.
2. When `bracket_depth == 0`, count leading spaces at the start of each logical line (reject mixed tabs/spaces or tabs if keeping v1 strict).
   - If `indent > indent_stack[-1]`: push `indent`, emit `INDENT`.
   - If `indent == indent_stack[-1]`: emit nothing.
   - If `indent < indent_stack[-1]`: pop and emit `DEDENT` until `indent_stack[-1] == indent`; if not found in stack, raise `IndentationError`.
3. At `EOF`: emit `NEWLINE` if the last line wasn't terminated, then emit one `DEDENT` for every non-zero entry remaining on `indent_stack`.

### Implicit Line Joining
- Increment `bracket_depth` on `(`, `[`, `{`; decrement on `)`, `]`, `}`.
- While `bracket_depth > 0`: ignore physical newlines (`NEWLINE` is suppressed, and indentation changes are ignored).

### Core Tokens
- **Literals:**
  - `INT`: decimal (and optionally `0x`/`0b`/`0o` + `_` separators), parsed into 64-bit signed integer.
  - `FLOAT`: decimal with `.` or `e`/`E` exponent.
  - `STRING`: `'...'` and `"..."` (plus `'''...'''` / `"""..."""` if needed), basic escapes (`\n`, `\t`, `\\`, `\'`, `\"`).
- **Identifiers & Keywords:**
  - `IDENT`: `[A-Za-z_][A-Za-z0-9_]*`
  - **Active keywords:** `def`, `class`, `return`, `if`, `elif`, `else`, `while`, `for`, `in`, `break`, `continue`, `pass`, `and`, `or`, `not`, `is`, `None`, `True`, `False`, `try`, `except`, `finally`, `raise`, `del`, `assert`
  - **Reserved for future expansion:** `async`, `await`, `yield` (lexer recognizes them as keywords now so future coroutine support doesn't break identifiers).
- **Operators & Delimiters:**
  - `+`, `-`, `*`, `/`, `//`, `%`, `**`
  - `=`, `+=`, `-=`, `*=`, `/=`, `//=`, `%=`
  - `==`, `!=`, `<`, `<=`, `>`, `>=`
  - `(`, `)`, `[`, `]`, `{`, `}`, `,`, `:`, `.`, `;`
  - Optional bitwise (easy to add early): `&`, `|`, `^`, `~`, `<<`, `>>`, `&=`, `|=`, `^=`, `<<=`, `>>=`

---

## 2. Loose Statement EBNF

```ebnf
program       := (NEWLINE | stmt)* EOF

stmt          := simple_stmt | compound_stmt

simple_stmt   := small_stmt (';' small_stmt)* [';'] NEWLINE

small_stmt    := assign_or_expr_stmt
               | return_stmt
               | break_stmt
               | continue_stmt
               | pass_stmt
               | raise_stmt
               | del_stmt
               | assert_stmt

return_stmt   := 'return' [expr_or_tuple]
break_stmt    := 'break'
continue_stmt := 'continue'
pass_stmt     := 'pass'
raise_stmt    := 'raise' [expr]
del_stmt      := 'del' target_list
assert_stmt   := 'assert' expr [',' expr]

compound_stmt := if_stmt
               | while_stmt
               | for_stmt
               | funcdef
               | classdef
               | try_stmt

if_stmt       := 'if' expr ':' block ('elif' expr ':' block)* ['else' ':' block]
while_stmt    := 'while' expr ':' block ['else' ':' block]
for_stmt      := 'for' target_list 'in' expr_or_tuple ':' block ['else' ':' block]

funcdef       := 'def' IDENT '(' [param_list] ')' ':' block
param_list    := param (',' param)* [',']
param         := IDENT ['=' expr]

classdef      := 'class' IDENT ['(' [expr_list] ')'] ':' block

try_stmt      := 'try' ':' block except_clause+ ['finally' ':' block]
               | 'try' ':' block 'finally' ':' block
except_clause := 'except' [expr ['as' IDENT]] ':' block

block         := NEWLINE INDENT stmt+ DEDENT
               | simple_stmt
```

### Single-Pass Assignment Parsing (`assign_or_expr_stmt`)
To avoid backtracking in a recursive-descent parser:
1. Parse `lhs = expr_or_tuple` (where `a, b` parses as a tuple expression).
2. If the next token is `=`:
   - Validate every element in `lhs` is an assignable target (`IDENT`, `obj.attr`, `obj[idx]`, or a nested tuple/list of targets), then emit an `Assign` AST node (optionally loop for chained `a = b = expr`).
3. Else if the next token is an augmented assignment (`+=`, `-=`, `*=`, `/=`, `//=`, `%=`, ...):
   - Validate `lhs` is a single assignable target (`IDENT`, `obj.attr`, or `obj[idx]`), parse `rhs`, emit `AugAssign`.
4. Otherwise, emit `ExprStmt(lhs)`.

---

## 3. Pratt Parser Expression Precedence

Ordered from **lowest** to **highest** binding power (BP):

| Level | Operators | Associativity / Form | Notes |
| :---: | :--- | :--- | :--- |
| 1 | `or` | Left-infix | Short-circuiting |
| 2 | `and` | Left-infix | Short-circuiting |
| 3 | `not` | Prefix unary | Lower than comparisons (`not a == b` parses as `not (a == b)`) |
| 4 | `==`, `!=`, `<`, `<=`, `>`, `>=`, `in`, `not in`, `is`, `is not` | Non-assoc / Left-infix | Two-token ops: `not in`, `is not`; chained `a < b < c` optional later |
| 5 | `\|` | Left-infix | Optional bitwise OR |
| 6 | `^` | Left-infix | Optional bitwise XOR |
| 7 | `&` | Left-infix | Optional bitwise AND |
| 8 | `<<`, `>>` | Left-infix | Optional shifts |
| 9 | `+`, `-` | Left-infix | Binary add / sub |
| 10 | `*`, `/`, `//`, `%` | Left-infix | Mul / truediv / floordiv / mod |
| 11 | `+x`, `-x`, `~x` | Prefix unary | Binds **looser** than `**` |
| 12 | `**` | **Right-infix** | `-2 ** 2` -> `-(2 ** 2) == -4`; `2 ** 3 ** 2` -> `2 ** (3 ** 2) == 512` |
| 13 | `.IDENT`, `(args)`, `[index_or_slice]` | Postfix trailers | Left-to-right chaining (`a.b(1)[0]`) |
| 14 | Atoms | Primary | Literals, `IDENT`, `(...)`, `[...]`, `{...}` |

### Atom Disambiguation (`(...)`, `[...]`, `{...}`)
- `(...)`:
  - `()` -> empty `Tuple`
  - `(e)` -> grouping (just `e`)
  - `(e,)` -> 1-element `Tuple`
  - `(e1, e2, ...)` -> `Tuple`
- `[...]`:
  - `[]` or `[e1, e2, ...]` (trailing comma allowed) -> `List`
- `{...}`:
  - `{}` -> empty `Dict`
  - `{k: v, ...}` -> `Dict` (if `:` follows the first expression)
  - `{e1, e2, ...}` -> `Set` (if `,` or `}` follows the first expression)

---

## 4. Deferred / Out-of-Scope for v1 (Future Expansion Hooks)

- **`async` / `await` / `yield`**: Keywords reserved in lexer. Later, `async` is a flag on `funcdef`/`for`/`with`, `await` slots in as a prefix operator at level 12.5 (between `**` and postfix, or just below `**`), and `yield` is a low-precedence expression/statement.
- **`with` (context managers)**: Out of scope for v1; slots cleanly into `compound_stmt`.
- **Chained comparisons (`a < b < c`)**: Easy to add at precedence level 4 by collecting a list of `(op, rhs)` pairs.
- **Comprehensions / `lambda` / `*args`, `**kwargs` / decorators / f-strings / `:=` / `global`, `nonlocal` / `match`**: Not needed for core container, GC, Treap, or LOB benchmarks.
