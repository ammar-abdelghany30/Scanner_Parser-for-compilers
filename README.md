# TINY Compiler Project: Scanner and Parser

A two-phase compiler project for the **TINY** language, written in C++ for the Design of Compilers course (Faculty of Engineering, Ain Shams University).

| Phase | Goal | Status |
|---|---|---|
| 1. Scanner | Break TINY source code into tokens | **Delivered** |
| 2. Parser | Check the tokens against the TINY grammar, accept or reject, and draw the syntax tree in a GUI | **In progress**, due Tuesday 15 December 2026 |

## The big picture

```
 TINY source text ──► Scanner ───────┐
                                     ├──► list of tokens ──► Parser ──► syntax tree ──► GUI draws it
 Token list text ──► Token Reader ───┘                         │
                                                      verdict: Accepted / Not accepted
```

Both inputs end in the same list of tokens (`std::vector<Token>`), so the parser never knows which path was used. The scanner is reused as it is, and the parser's own input is a token list typed or loaded by the user.

### Key terms

| Term | Meaning |
|---|---|
| Token | One labeled piece of the program, such as `x` with type `IDENTIFIER` |
| Grammar / EBNF | The rules for which tokens may follow which. EBNF writes repetition with `{ }` and optional parts with `[ ]` |
| Recursive descent | A parser with one function per grammar rule, the functions calling each other |
| AST (abstract syntax tree) | The tree of the program's structure, without punctuation such as `;` |
| Freezing | Agreeing on a shared file or struct and not changing it without telling everyone |

---

# Part 1: Scanner (delivered)

A lexical analyzer for TINY. It reads source code, splits it into tokens, and writes the list of `(token value, token type)` pairs to a file. Invalid tokens are reported as warnings on the screen.

## Features

- `getToken()` returns the next token from the input, together with its string value and type.
- `scanSource()` runs the scanner over a whole text and returns a `ScanResult`: the valid `tokens` plus a list of `warnings` (text and line number). The command-line program and the GUI both use it.
- Writes every valid token to an output file, one per line, in the form `value , TYPE`.
- Skips whitespace and `{ ... }` comments.
- Reports invalid input (bad characters, malformed words or numbers, unclosed comments) as warnings with the line number, without stopping the scan.
- Runs as a standalone Windows `.exe` with no third-party tools.

## Token types

| Token type | Example / value |
|---|---|
| `SEMICOLON` | `;` |
| `IF` | `if` |
| `THEN` | `then` |
| `ELSE` | `else` (extra: not in the course table, supported by the scanner, optional for the parser) |
| `END` | `end` |
| `REPEAT` | `repeat` |
| `UNTIL` | `until` |
| `IDENTIFIER` | `x`, `abc`, `xyz` |
| `ASSIGN` | `:=` |
| `READ` | `read` |
| `WRITE` | `write` |
| `LESSTHAN` | `<` |
| `EQUAL` | `=` |
| `PLUS` | `+` |
| `MINUS` | `-` |
| `MULT` | `*` |
| `DIV` | `/` |
| `OPENBRACKET` | `(` |
| `CLOSEDBRACKET` | `)` |
| `NUMBER` | `12`, `289` |

Two internal types are never written to the output file:

- `END_OF_FILE`: tells the caller that the input is finished.
- `ERROR_TOKEN`: an invalid token, reported as a warning only.

The spelling and case of the type names must match this table exactly, because the parser reads them back from text.

## Lexical rules

- **Keywords** are case-insensitive: `if`, `If`, and `IF` all give the type `IF`. The token's value keeps what the user typed.
- **Identifiers** consist of letters only, and are case-sensitive (`X` and `x` are different). A word that contains a digit (for example `abc1` or `aar12you`) is one invalid token.
- **Numbers** consist of digits only. A number followed by letters (for example `12x`) is one invalid token.
- **Comments** are written between `{` and `}` and produce no tokens. A comment that is never closed is reported as an error.
- A lone `:` (not followed by `=`) is an error.
- Any other unrecognized character (for example `@`, `#`, or a pasted `–`) is an error.

## Build (scanner)

Requires a `g++` that supports C++17, such as MinGW or MSYS2 MinGW-w64. Run from the project root, in PowerShell:

```
g++ -std=c++17 -Wall -Wextra -static `
  -Icommon -IScanner `
  common/tokens.cpp Scanner/scanner.cpp Scanner/main.cpp `
  -o dist/scanner.exe
```

- The backtick at the end of a line is PowerShell's line continuation, and **nothing may follow it, not even a space**. In `cmd`, join the four lines into one.
- `-static` bundles the runtime, so the exe runs on a clean Windows PC without extra DLLs.
- Silence means success. Only lines starting with `error:` stop the build.
- Create the `dist` folder first if it doesn't exist: `mkdir dist`.
- Do not use the run button in VS Code. It compiles only the open file and fails for this project.
- If the compiler prints nothing and the exe is not created in PowerShell with Anaconda active, run `conda deactivate` first, or build from the MSYS2 UCRT64 terminal.

## Usage (scanner)

```
scanner.exe <input file> [output file]
```

| Arguments given | Behavior |
|---|---|
| none | Asks for the input and output file names. Press Enter at the output prompt to use `output.txt` |
| input only | Writes tokens to `output.txt` |
| input and output | Writes tokens to the given output file |

Examples:

```
.\dist\scanner.exe test\input.txt
.\dist\scanner.exe test\input.txt tokens.txt
```

## Example

**Input** (`test/input.txt`):

```
{ sample program }
read x;
if x < 10 then
  write x + @
end
```

**Screen output:**

```
[Warning] Line 4: invalid token '@' (skipped)

Scanning finished: 12 token(s) written to 'output.txt', 1 warning(s).
```

**Output file** (`output.txt`):

```
read , READ
x , IDENTIFIER
; , SEMICOLON
if , IF
x , IDENTIFIER
< , LESSTHAN
10 , NUMBER
then , THEN
write , WRITE
x , IDENTIFIER
+ , PLUS
end , END
```

## How the scanner works

1. `main.cpp` reads the whole input file into a string and calls `scanSource`.
2. `scanSource` creates a `Scanner` and calls `getToken()` repeatedly until `END_OF_FILE` is returned. Valid tokens go into `ScanResult.tokens`, and `ERROR_TOKEN`s become entries in `ScanResult.warnings`.
3. `main.cpp` writes the tokens to the output file, prints the warnings with their line numbers, and prints a summary.

Inside the scanner, `getToken()` skips whitespace and comments, then decides by the first character:

- a letter starts `scanWord()`, which returns a keyword or an identifier (the keyword lookup is in `tokens.cpp`);
- a digit starts `scanNumber()`;
- anything else is matched as a symbol (`;`, `<`, `=`, `+`, `-`, `*`, `/`, `(`, `)`, `:=`) or reported as an error.

## What changed for the parser phase

The scanner's behavior and output file are unchanged. Only what is reusable moved:

| Change | Why |
|---|---|
| `scanSource()` and the `ScanResult` struct in `scanner.h` / `scanner.cpp` | The token-collecting loop used to live inside `main.cpp`. A function that returns the tokens and the warnings can be reused by the GUI, which has no console |
| `stringToType()` in `tokens.h` / `tokens.cpp` | The reverse of `typeToString`. It turns the text `"IDENTIFIER"` back into a token type so the parser can read a token list. It is case-sensitive and rejects `END_OF_FILE` and `ERROR_TOKEN` |
| `tokens.*` moved to `common/` | Both the scanner and the parser use it |

---

# Part 2: Parser (in progress)

## Objective

Given a list of tokens, implement the TINY parser using **recursive descent**, then:

1. State whether the program is **accepted** by the TINY grammar or not.
2. **Draw the syntax tree** in a GUI desktop application.

## Requirements from the course document

| Requirement | Meaning |
|---|---|
| Recursive descent, grammar converted to EBNF | One function per rule, loops written as `{ }` |
| Input: a list of `value , TYPE` lines | The format of the scanner's output file. Can be typed into a textbox or loaded from a file |
| Output 1 | Accepted or not accepted |
| Output 2 | Syntax tree drawn in a GUI. (Text output is only a fallback and loses the GUI marks) |
| Error handling | No file chosen, invalid file name, and any other error the design allows |
| Token types | Must match the course table exactly, with the same spelling and case |
| Deliverables | One document on LMS listing all team names, with the working GUI exe and screenshots of examples |
| Deadline | Tuesday 15 December 2026 |

## Input formats

The GUI offers two modes. Both produce the same list of tokens.

| Mode | Path |
|---|---|
| Source program | text → `scanSource` → tokens |
| Token list | text or file → token reader → tokens |

The token reader accepts lines such as `x , IDENTIFIER`. It must tolerate extra or missing spaces around the comma (`x ,IDENTIFIER`, `:=, ASSIGN`) and skip blank lines. It rejects a line with no comma or with an unknown type name.

## Grammar

The course document says the grammar is "given" but does not print it. This is the standard TINY grammar written in EBNF. **To be confirmed against the lecture notes.**

```
program      → stmt-seq
stmt-seq     → statement { ; statement }
statement    → if-stmt | repeat-stmt | assign-stmt | read-stmt | write-stmt
if-stmt      → if exp then stmt-seq [ else stmt-seq ] end
repeat-stmt  → repeat stmt-seq until exp
assign-stmt  → IDENTIFIER := exp
read-stmt    → read IDENTIFIER
write-stmt   → write exp
exp          → simple-exp [ ( < | = ) simple-exp ]
simple-exp   → term { ( + | - ) term }
term         → factor { ( * | / ) factor }
factor       → ( exp ) | NUMBER | IDENTIFIER
```

`else` is optional, so programs with and without it are both accepted. `;` separates statements, so a `;` before `end` or `until` is a syntax error.

## The syntax tree

The tree follows the textbook TINY figure. Statements are drawn as **rectangles**, expressions as **ellipses**. Horizontal lines link the statements of one sequence (`sibling`), and vertical lines link a node to its parts (`child`).

`common/ast.h` defines the single node type everyone shares:

```cpp
enum class NodeKind { READ, ASSIGN, IF, REPEAT, WRITE, OP, CONST, ID };

struct TreeNode {
    NodeKind    kind;
    std::string label;
    TreeNode*   child[3] = {nullptr, nullptr, nullptr};
    TreeNode*   sibling  = nullptr;
};
```

| Kind | `label` | Children |
|---|---|---|
| `READ` | variable name | none |
| `ASSIGN` | variable name | `child[0]` = expression |
| `WRITE` | none | `child[0]` = expression |
| `IF` | none | `child[0]` = test, `child[1]` = then-part, `child[2]` = else-part (or null) |
| `REPEAT` | none | `child[0]` = body, `child[1]` = test |
| `OP` | `<`, `=`, `+`, `-`, `*`, `/` | `child[0]`, `child[1]` = operands |
| `CONST` | the number | none |
| `ID` | the name | none |

A part that holds several statements is a chain linked by `sibling`. The parser builds each node at the moment it recognizes the rule, so there is no separate "tree building" step. Whoever receives a tree owns it and calls `freeTree(root)` when done.

## The verdict

A program is **Accepted** only if both checks pass:

1. The scanner or token reader reported **no problems**, and
2. The parser found **no syntax error**.

Otherwise the verdict is **Not accepted** and the window shows the reason. Two kinds of message are kept separate on screen:

- **Invalid input:** a bad character (`@`), a malformed word, a bad line in a token list, or an unknown type name.
- **Syntax error:** valid tokens in the wrong order (`x := ;`). The parser stops at the first syntax error and reports its position and the unexpected token.

The tree is drawn only for accepted programs.

## Tests the team must cover

| Input | Expected verdict |
|---|---|
| The instructor's factorial program | Accepted |
| `x := 4;` | Accepted |
| `x := 4 @;` | Not accepted (invalid input) |
| `x := ;` | Not accepted (syntax error) |
| `read x;` as the last statement (trailing `;`) | Not accepted |
| Missing `end`, or extra tokens after `end` | Not accepted |
| Empty input | Handle explicitly, without crashing |
| Token list with `x ,IDENTFIER` (typo) | Not accepted (bad type, with the line number) |
| The course document's example token list | Not accepted: it has `:=,ASSIGN` followed directly by `;,SEMICOLON`, the `1,NUMBER` is missing. Test also with a corrected copy |
| No file chosen, or a file that does not exist | Clear error message, no crash |

---

# Repository structure

```
Scanner_Parser-for-compilers/
├── README.md
├── Makefile                 (being updated for the new folders)
├── LICENSE
├── common/                  shared contracts, frozen
│   ├── tokens.h / tokens.cpp    TokenType, Token, typeToString, stringToType, lookupKeyword
│   └── ast.h                    TreeNode (the syntax tree node)
├── Scanner/                 phase 1, delivered
│   ├── scanner.h / scanner.cpp  Scanner class, scanSource, ScanResult
│   └── main.cpp                 command-line entry point
├── Parser/                  members 0 + 1
│   ├── parser.h / parser.cpp    recursive descent and the parse result
│   ├── token_reader.h / .cpp    reads "value , TYPE" lines into a token list
│   └── tree_printer.h / .cpp    prints a tree as indented text (tests, fallback)
├── tree/                    members 2 + 3
│   ├── tree_layout.h / .cpp     computes x, y for every node
│   └── tree_draw.h / .cpp       draws rectangles, ellipses, and lines
├── gui/                     members 4 + 5
│   └── gui_main.cpp             window, textbox, buttons, file dialog
├── test/                    test inputs and the scanner unit test
├── Sample_code/             sample inputs and outputs
├── docs/                    EBNF, report, screenshots
└── dist/                    built executables
```

**Dependency rules**

- `Scanner/` and `Parser/` never include each other. The parser only needs tokens.
- `tree/` needs only `common/ast.h`. It does not include the parser.
- Only `gui/` knows about both the scanner and the parser, and glues them together.

---

# Team organization

## Roles

| Members | Task | Folder |
|---|---|---|
| 0 (leader) + 1 | Grammar to EBNF, then the parser functions and token reader, then testing and validation | `Parser/`, `docs/` |
| 2 + 3 | Syntax tree layout and drawing, then the report | `tree/`, `docs/` |
| 4 + 5 | GUI code | `gui/` |

The leader also freezes the contracts, merges all work, wires the pipeline together, and builds the final exe.

Testers should write their cases **from the course document** (what must be accepted and rejected) before reading the parser code, so the tests do not just confirm the author's assumptions.

## Flow of tasks

1. **Setup:** confirm the grammar with the lecture notes and **freeze the contracts** (`tokens.h`, `ast.h`, the parser's input and output shapes).
2. **Grammar to EBNF** (members 0 + 1).
3. **In parallel, using the frozen contracts:**
   - parser functions that build the tree as they recognize each rule, and the token reader (0 + 1);
   - tree layout and drawing, developed on a hard-coded copy of the textbook tree (2 + 3);
   - GUI shell with a fake parser result (4 + 5).
4. **Integration:** textbox or file → scanner or token reader → parser → tree → drawing.
5. **Testing:** parser tests without the GUI first, then the whole application by hand, including every error case (0 + 1).
6. **Report, screenshots, exe, and submission** (2 + 3 for the document, the leader for the final build).

The GUI and the drawing start on day 1, not at the end.

## Timeline

| Dates | Work |
|---|---|
| Dec 5-6 | Freeze contracts. EBNF. Empty GUI window compiling. Layout started on the hard-coded tree |
| Dec 7-9 | Parser and token reader. Tree drawing. GUI shell |
| Dec 9-11 | Integration |
| Dec 10-13 | Testing and fixes |
| Dec 12-14 | Report and screenshots |
| Dec 14 | Freeze, build the exe, test on a clean machine |
| Dec 15 | Submit (buffer day) |

## Working agreements

1. **Frozen files:** `common/tokens.h`, `common/ast.h`, and the parser's public headers change only after the leader announces it to the team. A rename in one of them breaks three pairs at once.
2. Each pair edits **only its own folder**.
3. The `main` branch always builds. Work on a branch per pair (for example `parser`, `tree`, `gui`), and the leader merges.
4. Folder moves and renames happen in a single commit with `git mv`, announced beforehand.
5. Add `output/` folders (created by the VS Code run button) to `.gitignore`.

## Open decisions

| Decision | Current default |
|---|---|
| GUI toolkit | Plain Win32 with GDI: nothing to install, one self-contained exe. Qt is an alternative but needs a heavy install on every laptop. **To be confirmed by the leader** |
| Grammar | Standard TINY grammar above, to be checked against the lecture notes |
| Parser entry point | The GUI has its own entry point, and the scanner's `main.cpp` will be renamed `scanner_main.cpp` so a wildcard build never links two `main` functions |

---

# Team

All members are students at the Faculty of Engineering, Ain Shams University.

- Ammar Mohamed (team leader)
- Amr Wahidi
- Ali Abdelmaboud
- Belal Ahmed
- Omar Mohamed
- Hamza Basem

Course project for Design of Compilers. See `LICENSE` for license terms.
