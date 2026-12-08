# TINY Language Grammar (BNF)

## Rules

```
program        → stmt-sequence

stmt-sequence  → stmt-sequence ; statement
               | statement

statement      → if-stmt
               | repeat-stmt
               | assign-stmt
               | read-stmt
               | write-stmt

if-stmt        → if exp then stmt-sequence end
               | if exp then stmt-sequence else stmt-sequence end

repeat-stmt    → repeat stmt-sequence until exp

assign-stmt    → identifier := exp

read-stmt      → read identifier

write-stmt     → write exp

exp            → simple-exp comparison-op simple-exp
               | simple-exp

comparison-op  → < | =

simple-exp     → simple-exp addop term
               | term

addop          → + | -

term           → term mulop factor
               | factor

mulop          → * | /

factor         → ( exp )
               | number
               | identifier
```

## Terminals and token types

| In the grammar | Token type |
|---|---|
| `;` | `SEMICOLON` |
| `if`, `then`, `else`, `end` | `IF`, `THEN`, `ELSE`, `END` |
| `repeat`, `until` | `REPEAT`, `UNTIL` |
| `read`, `write` | `READ`, `WRITE` |
| `:=` | `ASSIGN` |
| `<`, `=` | `LESSTHAN`, `EQUAL` |
| `+`, `-`, `*`, `/` | `PLUS`, `MINUS`, `MULT`, `DIV` |
| `(`, `)` | `OPENBRACKET`, `CLOSEDBRACKET` |
| `identifier` | `IDENTIFIER` |
| `number` | `NUMBER` |

## Notes

- `;` **separates** statements, it does not end them. A `;` just before `end` or `until` is a syntax error.
- Operator precedence comes from the layers: `*` and `/` (in `term`) bind tighter than `+` and `-` (in `simple-exp`), which bind tighter than `<` and `=` (in `exp`).
- `stmt-sequence`, `simple-exp`, and `term` are **left-recursive**: each starts with itself. A recursive-descent parser cannot be written directly from them, so see `ebnf.md`.
- `else` is not in the course token table, but the grammar uses it and the scanner supports it.