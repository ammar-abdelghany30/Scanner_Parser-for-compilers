# TINY Compiler Project: Scanner & Parser

A complete two-phase compiler frontend for the **TINY** language written in C++17 for the **Design of Compilers** course (Faculty of Engineering, Ain Shams University).

| Phase | Goal | Status | Executable (in Releases & `dist/`) |
|---|---|---|---|
| **1. Scanner** | Tokenize TINY source code into `(value , TYPE)` pairs | **Delivered** | `scanner.exe` |
| **2. Parser & GUI** | Validate tokens via recursive descent and draw the AST | **Delivered** | `tiny_gui.exe` |

---

## Prebuilt Executables (Releases)

Both executables are available in **GitHub Releases** . They are statically linked standalone Windows binaries — **no compiler, runtime, or external DLLs are required to run them.**

### 1. `scanner.exe` (Phase 1 — CLI Scanner)

![scanner.exe console prompt](docs/scanner_cli.png)

- Download `scanner.exe` from **Releases** .
- **Important:** When running `scanner.exe` by double-clicking or passing a file name without a full path, **place your input `.txt` file in the same directory as `scanner.exe`**.
- **Usage:**
  - **Double-click / no arguments:** prompts for the input file name and output file name (press `Enter` to default to `output.txt`).
  - **Command line:**
    ```powershell
    .\scanner.exe input.txt
    .\scanner.exe input.txt tokens.txt
    ```
- **Output:** Writes one valid token per line in `value , TYPE` format, skips whitespace and `{ ... }` comments, and prints warnings with line numbers for invalid tokens (bad characters, malformed identifiers/numbers, lone `:`, unclosed `{`).

---

### 2. `tiny_gui.exe` (Phase 2 — Parser & Syntax Tree Visualizer)

![TINY Scanner and Parser GUI](docs/gui_app.png)

- Download `tiny_gui.exe` from **Releases** .
- **No dependencies required:** runs standalone on any Windows machine (`-static` build with embedded Windows manifest).
- **Two input modes** (switchable at the top-left):
  1. **Source program:** type/paste TINY source code, or load a `.txt` file via **Load file...**. The integrated scanner tokenizes the program before parsing.
  2. **Token list:** type/paste `value , TYPE` lines (matching `scanner.exe` output), or load a `.txt` file via **Load file...**. Supports UTF-8 / ASCII text files (UTF-8 BOM is stripped; UTF-16 files are detected with a clear prompt).
- **Interactive Syntax Tree View:**
  - Click **Parse** to display the verdict (**`Accepted`** in green, or **`Invalid input: ...`** / **`Syntax error: ...`** in red) and draw the AST when accepted.
  - **Fit tree** (or double-click the canvas) scales the full tree into view.
  - **`Ctrl` + mouse wheel** zooms (`0.25x`–`3.0x`) around the cursor; **click-and-drag**, scrollbars, mouse wheel (`Shift` + wheel for horizontal), and arrow/`Home`/`End` keys pan the tree.

---

## Building from Source

Requires a C++17 `g++` toolchain with modern Win32 headers (e.g., **MSYS2 UCRT64**). Run all commands from the repository root in PowerShell.

> **Note:** On Windows with MinGW.org (GCC 6.x) or Anaconda `(base)` on `PATH`, prepend `C:\msys64\ucrt64\bin` to `PATH` first (or build from the MSYS2 UCRT64 terminal).

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
New-Item -ItemType Directory -Force -Path dist, build | Out-Null
```

### Build `scanner.exe`

```powershell
g++ -std=c++17 -Wall -Wextra -static `
  -Icommon -IScanner `
  common/tokens.cpp Scanner/scanner.cpp Scanner/main.cpp `
  -o dist/scanner.exe
```

### Build `tiny_gui.exe`

`gui/gui_manifest.rc` must be compiled with `windres` and linked so Windows enables Common Controls v6 and Per-Monitor V2 DPI scaling:

```powershell
windres gui/gui_manifest.rc -O coff -o build/gui_manifest.res
g++ -std=c++17 -Wall -Wextra -static `
  -Icommon -IScanner -IParser -Itree `
  common/tokens.cpp Scanner/scanner.cpp Parser/parser.cpp Parser/token_reader.cpp `
  tree/tree_layout.cpp tree/tree_draw.cpp gui/gui_main.cpp build/gui_manifest.res `
  -lgdi32 -lcomdlg32 -lcomctl32 -mwindows `
  -o dist/tiny_gui.exe
```

### Build & Run Unit Tests

```powershell
# Scanner tests
g++ -std=c++17 -Wall -Wextra -static `
  -Icommon -IScanner `
  common/tokens.cpp Scanner/scanner.cpp test/scanner_test.cpp `
  -o test/scanner_test.exe
.\test\scanner_test.exe

# Parser & token reader tests
g++ -std=c++17 -Wall -Wextra -static `
  common/tokens.cpp Parser/token_reader.cpp Parser/parser.cpp `
  Parser/tree_printer.cpp test/parser_test.cpp `
  -o test/parser_test.exe
.\test\parser_test.exe
```

---

## Architecture & Design



### Key Design Choices

- **Modular Decoupling:**
  - `common/` (`tokens.h/.cpp`, `ast.h`) holds the frozen shared contracts (`TokenType`, `Token`, `TreeNode`).
  - `Scanner/` and `Parser/` never include each other.
  - `tree/` depends only on `common/ast.h` and is completely decoupled from scanning and parsing.
  - `gui/` is the sole integration layer gluing `Scanner/`, `Parser/`, and `tree/`.
- **EBNF & LL(1) Recursive Descent (`docs/EBNF.md`, `Parser/parser.cpp`):**
  - Left recursion in `stmt-sequence`, `simple-exp`, and `term` is eliminated using EBNF repetition (`{ ... }`), and optional clauses (`else`, comparison operator) use `[ ... ]`.
  - One parser method per EBNF non-terminal (`program`, `stmtSequence`, `statement`, `ifStmt`, `repeatStmt`, `assignStmt`, `readStmt`, `writeStmt`, `exp`, `simpleExp`, `term`, `factor`) with single-token lookahead.
  - Semicolon (`;`) is strictly a statement separator, so trailing semicolons before `end`, `else`, `until`, or EOF are rejected.
  - Operator precedence (`*`/`/` > `+`/`-` > `<`/`=`) and left-associativity emerge naturally from the grammar layers; comparison operators are non-associative.
  - RAII node tracking in `Parser` guarantees all partially allocated `TreeNode`s are freed on syntax error with zero leaks.
- **Input Validation & Separate Error Channels:**
  - **Invalid input** (scanner lexical warnings, missing commas, unknown/misspelled types, mismatched token value/type, or UTF-16 files in `token_reader.cpp`) is caught before parsing.
  - **Syntax error** stops at the first unexpected token or EOF and reports the token position and expected construct.
- **AST Layout & Rendering (`tree/` & `gui/`):**
  - Statements (`READ`, `ASSIGN`, `IF`, `REPEAT`, `WRITE`) render as **rectangles**; expressions (`OP`, `CONST`, `ID`) render as **ellipses**.
  - Horizontal lines connect sibling statements in a sequence; vertical lines connect parent nodes to children.
  - Bottom-up subtree-width measurement (`tree_layout.cpp`) prevents overlapping branches; `gui_main.cpp` uses offscreen double-buffering for flicker-free zooming and panning.

### Supported Token Types

| Token Type | Example / Value | Token Type | Example / Value |
|---|---|---|---|
| `SEMICOLON` | `;` | `WRITE` | `write` |
| `IF` | `if` | `LESSTHAN` | `<` |
| `THEN` | `then` | `EQUAL` | `=` |
| `ELSE` | `else` | `PLUS` | `+` |
| `END` | `end` | `MINUS` | `-` |
| `REPEAT` | `repeat` | `MULT` | `*` |
| `UNTIL` | `until` | `DIV` | `/` |
| `IDENTIFIER` | `x`, `abc`, `fact` | `OPENBRACKET` | `(` |
| `ASSIGN` | `:=` | `CLOSEDBRACKET` | `)` |
| `READ` | `read` | `NUMBER` | `12`, `289` |

*(Keywords are case-insensitive during scanning; `IDENTIFIER` consists of letters only; `NUMBER` consists of digits only.)*

---

## Repository Structure

```text
Scanner_Parser-for-compilers/
├── README.md
├── LICENSE
├── common/                      Shared frozen contracts
│   ├── tokens.h / tokens.cpp    TokenType, Token, typeToString, stringToType, lookupKeyword
│   └── ast.h                    TreeNode AST struct, isStatement, freeTree
├── Scanner/                     Phase 1: Lexical analyzer
│   ├── scanner.h / scanner.cpp  Scanner class, scanSource, ScanResult
│   └── main.cpp                 CLI entry point (scanner.exe)
├── Parser/                      Phase 2: Syntax analyzer
│   ├── parser.h / parser.cpp    Recursive-descent parser, ParseResult, parseTokens
│   ├── token_reader.h / .cpp    Reads & validates "value , TYPE" lines
│   └── tree_printer.h / .cpp    Indented text AST printer (tests & fallback)
├── tree/                        Syntax tree layout and Win32 GDI rendering
│   ├── tree_layout.h / .cpp     Subtree-width layout and node coordinates
│   └── tree_draw.h / .cpp       Scaled GDI drawing of nodes, labels, and edges
├── gui/                         Win32 desktop application
│   ├── gui_main.cpp             Window, controls, file dialog, zoom/pan, pipeline glue
│   └── gui_manifest.rc          Common Controls v6 & PerMonitorV2 DPI manifest
├── test/                        Unit tests and sample test inputs
│   ├── scanner_test.cpp         Scanner unit tests
│   └── parser_test.cpp          Parser, token reader, and AST unit tests
├── Sample_code/                 Course factorial example (source & token list)
├── docs/                        BNF, EBNF, project spec, DFA notes, screenshots
└── dist/                        Built standalone executables
```

---

## Team Members


- **Ammar Mohamed** 
- **Amr Wahidi** 
- **Ali Abdelmaboud** 
- **Belal Ahmed** 
- **Omar Mohamed** 
- **Hamza Basem**

See [LICENSE](LICENSE) for license terms.
