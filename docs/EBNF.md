# TINY Language Grammar (EBNF)

The same language as `bnf.md`, rewritten so that a recursive-descent parser can follow it directly: no left recursion, with loops and optional parts written explicitly.

![alt text](image.png)

## Notation

| Symbol | Meaning | In code |
|---|---|---|
| `{ x }` | `x` repeated zero or more times | a `while` loop |
| `[ x ]` | `x` is optional | an `if` |
| `( a \| b )` | choose one of `a` or `b` | an `if` / `else` on the next token |
| `'text'` | a terminal: the token itself | consume that token |

Terminals are quoted because `(` and `)` are also real tokens in this language. Without quotes, `( exp )` could mean either grouping or the brackets of the language.

## Rules

```
program        → stmt-sequence

stmt-sequence  → statement { ';' statement }

statement      → if-stmt
               | repeat-stmt
               | assign-stmt
               | read-stmt
               | write-stmt

if-stmt        → 'if' exp 'then' stmt-sequence [ 'else' stmt-sequence ] 'end'

repeat-stmt    → 'repeat' stmt-sequence 'until' exp

assign-stmt    → identifier ':=' exp

read-stmt      → 'read' identifier

write-stmt     → 'write' exp

exp            → simple-exp [ comparison-op simple-exp ]

comparison-op  → '<' | '='

simple-exp     → term { addop term }

addop          → '+' | '-'

term           → factor { mulop factor }

mulop          → '*' | '/'

factor         → '(' exp ')'
               | number
               | identifier
```

## What changed from the BNF

| Rule | BNF | EBNF | Why |
|---|---|---|---|
| `stmt-sequence` | `stmt-sequence ; statement \| statement` | `statement { ';' statement }` | Removes left recursion |
| `simple-exp` | `simple-exp addop term \| term` | `term { addop term }` | Removes left recursion |
| `term` | `term mulop factor \| factor` | `factor { mulop factor }` | Removes left recursion |
| `if-stmt` | two alternatives | one rule with `[ 'else' ... ]` | Merges the two forms, which share their first part |
| `exp` | `simple-exp comparison-op simple-exp \| simple-exp` | `simple-exp [ comparison-op simple-exp ]` | Merges the two alternatives |

All other rules are copied unchanged. The language accepted is identical, only the notation differs.


## One function per rule

| Rule | Function | Core logic |
|---|---|---|
| `program` | `program()` | call `stmtSequence()` |
| `stmt-sequence` | `stmtSequence()` | `statement()`, then `while` next token is `;` |
| `statement` | `statement()` | choose by the next token (table below) |
| `if-stmt` | `ifStmt()` | `if` is optional for the `else` part |
| `repeat-stmt` | `repeatStmt()` | straight line of matches |
| `assign-stmt` | `assignStmt()` | straight line of matches |
| `read-stmt` | `readStmt()` | straight line of matches |
| `write-stmt` | `writeStmt()` | straight line of matches |
| `exp` | `exp()` | `simpleExp()`, then optional comparison |
| `simple-exp` | `simpleExp()` | `term()`, then `while` next token is `+` or `-` |
| `term` | `term()` | `factor()`, then `while` next token is `*` or `/` |
| `factor` | `factor()` | choose by the next token |

`comparison-op`, `addop`, and `mulop` don't need functions of their own. Their tests sit inside `exp`, `simpleExp`, and `term`.

## Which next token chooses the rule

| Function | Next token | Choice |
|---|---|---|
| `statement()` | `IF` | `ifStmt()` |
| | `REPEAT` | `repeatStmt()` |
| | `IDENTIFIER` | `assignStmt()` |
| | `READ` | `readStmt()` |
| | `WRITE` | `writeStmt()` |
| | anything else | syntax error |
| `factor()` | `OPENBRACKET` | `'(' exp ')'` |
| | `NUMBER` | number |
| | `IDENTIFIER` | identifier |
| | anything else | syntax error |

The parser never needs to look more than **one token ahead**.

## Trace: `1 + 2 * 3`
1. `exp()` calls `simpleExp()`, which calls `term()`, which calls `factor()`. The token is `NUMBER 1`.
2. `term()`'s loop looks at the next token, `+`. It is not `*` or `/`, so `term()` returns `1`.
3. `simpleExp()`'s loop sees `+`, so it consumes it and calls `term()` again.
4. That `term()` reads `factor()` = `2`, sees `*`, consumes it, reads `factor()` = `3`, and builds `2 * 3`.
5. Back in `simpleExp()`, no more `+` or `-`, so it returns `1 + (2 * 3)`.
6. `exp()` sees no `<` or `=`, so the optional part is skipped.

The multiplication ends up lower in the tree than the addition, which is why `*` has higher precedence.