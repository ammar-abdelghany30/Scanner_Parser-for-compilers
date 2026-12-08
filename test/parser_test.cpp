// parser_test.cpp - unit tests for the TINY recursive-descent parser,
// token list reader, and indented AST printer.
//
// Build (from the project root, in PowerShell):
//   g++ -std=c++17 -Wall -Wextra -static `
//     common/tokens.cpp Parser/token_reader.cpp Parser/parser.cpp `
//     Parser/tree_printer.cpp test/parser_test.cpp -o test/parser_test.exe
//
// Run:
//   .\test\parser_test.exe

#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "../common/ast.h"
#include "../common/tokens.h"
#include "../Parser/parser.h"
#include "../Parser/token_reader.h"
#include "../Parser/tree_printer.h"

namespace {

int failures = 0;

// Reports one test assertion and increments the failure counter on mismatch.
void report(const std::string& name, bool ok, const std::string& detail = "") {
    if (ok) {
        std::cout << "PASS  " << name << '\n';
        return;
    }
    ++failures;
    std::cout << "FAIL  " << name;
    if (!detail.empty()) {
        std::cout << "\n  detail: " << detail;
    }
    std::cout << '\n';
}

// Parses a "value , TYPE" token list string through readTokenList + parseTokens.
// Fails the test immediately if readTokenList reports lexical/format errors.
ParseResult parseList(const std::string& tokenLines) {
    TokenReadResult tr = readTokenList(tokenLines);
    if (!tr.errors.empty()) {
        return {false, nullptr, "TokenReader error: " + tr.errors.front()};
    }
    return parseTokens(tr.tokens);
}

// Helper for verifying programs that MUST be accepted and match an expected AST dump.
void checkAccepted(const std::string& name,
                   const std::string& tokenLines,
                   const std::string& expectedTree) {
    ParseResult pr = parseList(tokenLines);
    if (!pr.ok || pr.root == nullptr) {
        report(name, false, "expected Accepted, got error: " + pr.error);
        freeTree(pr.root);
        return;
    }
    const std::string gotTree = formatTree(pr.root);
    report(name, gotTree == expectedTree,
           "expected tree:\n" + expectedTree + "got tree:\n" + gotTree);
    freeTree(pr.root);
}

// Helper for verifying programs that MUST be rejected with a syntax error.
void checkRejected(const std::string& name, const std::vector<Token>& tokens) {
    ParseResult pr = parseTokens(tokens);
    const bool ok = !pr.ok && pr.root == nullptr && !pr.error.empty();
    report(name, ok, pr.ok ? "unexpectedly accepted" : pr.error);
    freeTree(pr.root);
}

// Convenience overload accepting "value , TYPE" token list text.
void checkRejectedList(const std::string& name, const std::string& tokenLines) {
    TokenReadResult tr = readTokenList(tokenLines);
    if (!tr.errors.empty()) {
        report(name, false, "invalid test token list: " + tr.errors.front());
        return;
    }
    checkRejected(name, tr.tokens);
}

} // namespace

int main() {
    // =========================================================================
    // 1. Token Reader Tests ("value , TYPE" input format)
    // =========================================================================

    // Empty input produces no tokens and no errors (the parser rejects empty input).
    {
        TokenReadResult r = readTokenList("");
        report("token_reader: empty input",
               r.tokens.empty() && r.errors.empty());
    }

    // Extra/missing spaces around commas, tabs, CRLF line endings, and blank lines.
    {
        TokenReadResult r = readTokenList(
            "\r\n"
            "   \t  \n"
            "read ,READ\r\n"
            "x, IDENTIFIER\n"
            "  :=  ,  ASSIGN  \n"
            "4,NUMBER\n");
        const bool ok = r.errors.empty() && r.tokens.size() == 4 &&
                        r.tokens[0].value == "read" && r.tokens[0].type == TokenType::READ &&
                        r.tokens[1].value == "x"    && r.tokens[1].type == TokenType::IDENTIFIER &&
                        r.tokens[2].value == ":="   && r.tokens[2].type == TokenType::ASSIGN &&
                        r.tokens[3].value == "4"    && r.tokens[3].type == TokenType::NUMBER;
        report("token_reader: whitespace and blank-line tolerance", ok);
    }

    // Malformed lines: missing comma, empty value, empty type, typo, wrong case,
    // and internal-only token types (END_OF_FILE / ERROR_TOKEN).
    {
        TokenReadResult r = readTokenList(
            "x IDENTIFIER\n"        // Line 1: missing comma
            " , IDENTIFIER\n"       // Line 2: missing token value
            "x , \n"                // Line 3: missing token type
            "x ,IDENTFIER\n"        // Line 4: typo in type name
            "x , identifier\n"      // Line 5: case-sensitive type mismatch
            "eof , END_OF_FILE\n"   // Line 6: internal type rejected
            "bad , ERROR_TOKEN\n"); // Line 7: internal type rejected
        report("token_reader: rejects all 7 invalid lines",
               r.errors.size() == 7 && r.tokens.empty(),
               "got " + std::to_string(r.errors.size()) + " errors");
        report("token_reader: typo error includes line number",
               r.errors.size() >= 4 && r.errors[3].find("Line 4") != std::string::npos,
               r.errors.size() >= 4 ? r.errors[3] : "");
    }

    // =========================================================================
    // 2. Basic Statements & Control Flow (Valid Grammar Rules)
    // =========================================================================

    // read-stmt -> 'read' identifier
    checkAccepted(
        "stmt: read x",
        "read , READ\n"
        "x , IDENTIFIER\n",
        "Read: x\n");

    // assign-stmt -> identifier ':=' exp
    checkAccepted(
        "stmt: x := 4",
        "x , IDENTIFIER\n"
        ":= , ASSIGN\n"
        "4 , NUMBER\n",
        "Assign to: x\n"
        "  Const: 4\n");

    // write-stmt -> 'write' exp
    checkAccepted(
        "stmt: write x",
        "write , WRITE\n"
        "x , IDENTIFIER\n",
        "Write\n"
        "  Id: x\n");

    // stmt-sequence -> statement { ';' statement } (siblings at same level)
    checkAccepted(
        "stmt-sequence: three statements separated by semicolons",
        "read , READ\n"
        "x , IDENTIFIER\n"
        "; , SEMICOLON\n"
        "x , IDENTIFIER\n"
        ":= , ASSIGN\n"
        "x , IDENTIFIER\n"
        "+ , PLUS\n"
        "1 , NUMBER\n"
        "; , SEMICOLON\n"
        "write , WRITE\n"
        "x , IDENTIFIER\n",
        "Read: x\n"
        "Assign to: x\n"
        "  Op: +\n"
        "    Id: x\n"
        "    Const: 1\n"
        "Write\n"
        "  Id: x\n");

    // if-stmt without optional else: 'if' exp 'then' stmt-sequence 'end'
    checkAccepted(
        "if-stmt: without else",
        "if , IF\n"
        "0 , NUMBER\n"
        "< , LESSTHAN\n"
        "x , IDENTIFIER\n"
        "then , THEN\n"
        "write , WRITE\n"
        "x , IDENTIFIER\n"
        "end , END\n",
        "If\n"
        "  Op: <\n"
        "    Const: 0\n"
        "    Id: x\n"
        "  Write\n"
        "    Id: x\n");

    // if-stmt with optional else: 'if' exp 'then' stmt-sequence 'else' stmt-sequence 'end'
    checkAccepted(
        "if-stmt: with else",
        "if , IF\n"
        "x , IDENTIFIER\n"
        "= , EQUAL\n"
        "0 , NUMBER\n"
        "then , THEN\n"
        "write , WRITE\n"
        "1 , NUMBER\n"
        "else , ELSE\n"
        "write , WRITE\n"
        "2 , NUMBER\n"
        "end , END\n",
        "If\n"
        "  Op: =\n"
        "    Id: x\n"
        "    Const: 0\n"
        "  Write\n"
        "    Const: 1\n"
        "  Write\n"
        "    Const: 2\n");

    // repeat-stmt -> 'repeat' stmt-sequence 'until' exp
    checkAccepted(
        "repeat-stmt: two-statement body",
        "repeat , REPEAT\n"
        "x , IDENTIFIER\n"
        ":= , ASSIGN\n"
        "x , IDENTIFIER\n"
        "- , MINUS\n"
        "1 , NUMBER\n"
        "; , SEMICOLON\n"
        "write , WRITE\n"
        "x , IDENTIFIER\n"
        "until , UNTIL\n"
        "x , IDENTIFIER\n"
        "= , EQUAL\n"
        "0 , NUMBER\n",
        "Repeat\n"
        "  Assign to: x\n"
        "    Op: -\n"
        "      Id: x\n"
        "      Const: 1\n"
        "  Write\n"
        "    Id: x\n"
        "  Op: =\n"
        "    Id: x\n"
        "    Const: 0\n");

    // Nested if inside else branch (verifies each 'if' matches its own 'end').
    checkAccepted(
        "if-stmt: nested if inside else",
        "if , IF\n"
        "a , IDENTIFIER\n"
        "< , LESSTHAN\n"
        "b , IDENTIFIER\n"
        "then , THEN\n"
        "write , WRITE\n"
        "1 , NUMBER\n"
        "else , ELSE\n"
        "if , IF\n"
        "b , IDENTIFIER\n"
        "< , LESSTHAN\n"
        "c , IDENTIFIER\n"
        "then , THEN\n"
        "write , WRITE\n"
        "2 , NUMBER\n"
        "else , ELSE\n"
        "write , WRITE\n"
        "3 , NUMBER\n"
        "end , END\n"
        "end , END\n",
        "If\n"
        "  Op: <\n"
        "    Id: a\n"
        "    Id: b\n"
        "  Write\n"
        "    Const: 1\n"
        "  If\n"
        "    Op: <\n"
        "      Id: b\n"
        "      Id: c\n"
        "    Write\n"
        "      Const: 2\n"
        "    Write\n"
        "      Const: 3\n");

    // =========================================================================
    // 3. Instructor Factorial Program (Full Textbook Figure 3.9 AST)
    // =========================================================================
    checkAccepted(
        "factorial program: matches textbook Figure 3.9 AST",
        "read , READ\n"
        "x , IDENTIFIER\n"
        "; , SEMICOLON\n"
        "if , IF\n"
        "0 , NUMBER\n"
        "< , LESSTHAN\n"
        "x , IDENTIFIER\n"
        "then , THEN\n"
        "fact , IDENTIFIER\n"
        ":= , ASSIGN\n"
        "1 , NUMBER\n"
        "; , SEMICOLON\n"
        "repeat , REPEAT\n"
        "fact , IDENTIFIER\n"
        ":= , ASSIGN\n"
        "fact , IDENTIFIER\n"
        "* , MULT\n"
        "x , IDENTIFIER\n"
        "; , SEMICOLON\n"
        "x , IDENTIFIER\n"
        ":= , ASSIGN\n"
        "x , IDENTIFIER\n"
        "- , MINUS\n"
        "1 , NUMBER\n"
        "until , UNTIL\n"
        "x , IDENTIFIER\n"
        "= , EQUAL\n"
        "0 , NUMBER\n"
        "; , SEMICOLON\n"
        "write , WRITE\n"
        "fact , IDENTIFIER\n"
        "end , END\n",
        "Read: x\n"
        "If\n"
        "  Op: <\n"
        "    Const: 0\n"
        "    Id: x\n"
        "  Assign to: fact\n"
        "    Const: 1\n"
        "  Repeat\n"
        "    Assign to: fact\n"
        "      Op: *\n"
        "        Id: fact\n"
        "        Id: x\n"
        "    Assign to: x\n"
        "      Op: -\n"
        "        Id: x\n"
        "        Const: 1\n"
        "    Op: =\n"
        "      Id: x\n"
        "      Const: 0\n"
        "  Write\n"
        "    Id: fact\n");

    // =========================================================================
    // 4. Expression Precedence, Associativity, and Parentheses
    // =========================================================================

    // Multiplication binds tighter than addition: 1 + 2 * 3 -> 1 + (2 * 3).
    checkAccepted(
        "precedence: 1 + 2 * 3",
        "write , WRITE\n"
        "1 , NUMBER\n"
        "+ , PLUS\n"
        "2 , NUMBER\n"
        "* , MULT\n"
        "3 , NUMBER\n",
        "Write\n"
        "  Op: +\n"
        "    Const: 1\n"
        "    Op: *\n"
        "      Const: 2\n"
        "      Const: 3\n");

    // Parentheses override precedence: (1 + 2) * 3.
    checkAccepted(
        "parentheses: (1 + 2) * 3",
        "write , WRITE\n"
        "( , OPENBRACKET\n"
        "1 , NUMBER\n"
        "+ , PLUS\n"
        "2 , NUMBER\n"
        ") , CLOSEDBRACKET\n"
        "* , MULT\n"
        "3 , NUMBER\n",
        "Write\n"
        "  Op: *\n"
        "    Op: +\n"
        "      Const: 1\n"
        "      Const: 2\n"
        "    Const: 3\n");

    // Arithmetic binds tighter than comparison: a + b < c * d.
    checkAccepted(
        "precedence: arithmetic tighter than comparison",
        "if , IF\n"
        "a , IDENTIFIER\n"
        "+ , PLUS\n"
        "b , IDENTIFIER\n"
        "< , LESSTHAN\n"
        "c , IDENTIFIER\n"
        "* , MULT\n"
        "d , IDENTIFIER\n"
        "then , THEN\n"
        "write , WRITE\n"
        "1 , NUMBER\n"
        "end , END\n",
        "If\n"
        "  Op: <\n"
        "    Op: +\n"
        "      Id: a\n"
        "      Id: b\n"
        "    Op: *\n"
        "      Id: c\n"
        "      Id: d\n"
        "  Write\n"
        "    Const: 1\n");

    // Left-associativity of '-' (in simpleExp): 10 - 3 - 2 -> (10 - 3) - 2.
    checkAccepted(
        "associativity: 10 - 3 - 2 is left-associative",
        "write , WRITE\n"
        "10 , NUMBER\n"
        "- , MINUS\n"
        "3 , NUMBER\n"
        "- , MINUS\n"
        "2 , NUMBER\n",
        "Write\n"
        "  Op: -\n"
        "    Op: -\n"
        "      Const: 10\n"
        "      Const: 3\n"
        "    Const: 2\n");

    // Left-associativity of '/' (in term): 12 / 3 / 2 -> (12 / 3) / 2.
    checkAccepted(
        "associativity: 12 / 3 / 2 is left-associative",
        "write , WRITE\n"
        "12 , NUMBER\n"
        "/ , DIV\n"
        "3 , NUMBER\n"
        "/ , DIV\n"
        "2 , NUMBER\n",
        "Write\n"
        "  Op: /\n"
        "    Op: /\n"
        "      Const: 12\n"
        "      Const: 3\n"
        "    Const: 2\n");

    // =========================================================================
    // 5. Syntax Error & Edge-Case Validation (Must Reject Without Crashing)
    // =========================================================================

    // Empty token stream and END_OF_FILE-only stream must be rejected cleanly.
    checkRejected("error: empty token list", {});
    checkRejected("error: END_OF_FILE-only token list",
                  {{"", TokenType::END_OF_FILE}});

    // Explicit trailing END_OF_FILE after a valid statement is allowed.
    {
        ParseResult pr = parseTokens({
            {"read", TokenType::READ},
            {"x", TokenType::IDENTIFIER},
            {"", TokenType::END_OF_FILE}
        });
        report("edge: accepts explicit trailing END_OF_FILE",
               pr.ok && formatTree(pr.root) == "Read: x\n");
        freeTree(pr.root);
    }

    // Semicolon is a separator, NOT a terminator: trailing ';' must fail everywhere.
    checkRejectedList(
        "error: trailing semicolon at EOF (read x;)",
        "read , READ\n"
        "x , IDENTIFIER\n"
        "; , SEMICOLON\n");

    checkRejectedList(
        "error: trailing semicolon before end",
        "if , IF\n"
        "x , IDENTIFIER\n"
        "< , LESSTHAN\n"
        "1 , NUMBER\n"
        "then , THEN\n"
        "write , WRITE\n"
        "x , IDENTIFIER\n"
        "; , SEMICOLON\n"
        "end , END\n");

    checkRejectedList(
        "error: trailing semicolon before else",
        "if , IF\n"
        "x , IDENTIFIER\n"
        "< , LESSTHAN\n"
        "1 , NUMBER\n"
        "then , THEN\n"
        "write , WRITE\n"
        "x , IDENTIFIER\n"
        "; , SEMICOLON\n"
        "else , ELSE\n"
        "write , WRITE\n"
        "0 , NUMBER\n"
        "end , END\n");

    checkRejectedList(
        "error: trailing semicolon before until",
        "repeat , REPEAT\n"
        "x , IDENTIFIER\n"
        ":= , ASSIGN\n"
        "x , IDENTIFIER\n"
        "- , MINUS\n"
        "1 , NUMBER\n"
        "; , SEMICOLON\n"
        "until , UNTIL\n"
        "x , IDENTIFIER\n"
        "= , EQUAL\n"
        "0 , NUMBER\n");

    // Missing ';' between adjacent statements.
    checkRejectedList(
        "error: missing semicolon between statements",
        "read , READ\n"
        "x , IDENTIFIER\n"
        "write , WRITE\n"
        "x , IDENTIFIER\n");

    // Course PDF page 3 example token list (missing 1,NUMBER after :=,ASSIGN).
    checkRejectedList(
        "error: course PDF example (missing RHS expression in fact := ;)",
        "read,READ\n"
        "x, IDENTIFIER\n"
        ";,SEMICOLON\n"
        "if,IF\n"
        "0,NUMBER\n"
        "<,LESSTHAN\n"
        "x,IDENTIFIER\n"
        "then,THEN\n"
        "fact, IDENTIFIER\n"
        ":=,ASSIGN\n"
        ";,SEMICOLON\n"
        "repeat,REPEAT\n"
        "fact, IDENTIFIER\n"
        ":=,ASSIGN\n"
        "fact, IDENTIFIER\n"
        "*,MULT\n"
        "x, IDENTIFIER\n"
        ";,SEMICOLON\n"
        "x, IDENTIFIER\n"
        ":=,ASSIGN\n"
        "x, IDENTIFIER\n"
        "-,MINUS\n"
        "1,NUMBER\n"
        "until,UNTIL\n"
        "x, IDENTIFIER\n"
        "=,EQUAL\n"
        "0,NUMBER\n"
        ";,SEMICOLON\n"
        "write,WRITE\n"
        "fact, IDENTIFIER\n"
        "end,END\n");

    // Missing keywords / unclosed blocks / empty bodies.
    checkRejectedList(
        "error: missing 'then' in if-stmt",
        "if , IF\n"
        "0 , NUMBER\n"
        "< , LESSTHAN\n"
        "x , IDENTIFIER\n"
        "write , WRITE\n"
        "x , IDENTIFIER\n"
        "end , END\n");

    checkRejectedList(
        "error: missing 'end' in if-stmt",
        "if , IF\n"
        "0 , NUMBER\n"
        "< , LESSTHAN\n"
        "x , IDENTIFIER\n"
        "then , THEN\n"
        "write , WRITE\n"
        "x , IDENTIFIER\n");

    checkRejectedList(
        "error: missing 'until' in repeat-stmt",
        "repeat , REPEAT\n"
        "read , READ\n"
        "x , IDENTIFIER\n");

    checkRejectedList(
        "error: empty then-part in if-stmt",
        "if , IF\n"
        "0 , NUMBER\n"
        "< , LESSTHAN\n"
        "x , IDENTIFIER\n"
        "then , THEN\n"
        "end , END\n");

    checkRejectedList(
        "error: empty repeat body",
        "repeat , REPEAT\n"
        "until , UNTIL\n"
        "x , IDENTIFIER\n"
        "= , EQUAL\n"
        "0 , NUMBER\n");

    // Extra tokens remaining after the end of a valid program.
    checkRejectedList(
        "error: extra token after program end",
        "if , IF\n"
        "0 , NUMBER\n"
        "< , LESSTHAN\n"
        "x , IDENTIFIER\n"
        "then , THEN\n"
        "write , WRITE\n"
        "x , IDENTIFIER\n"
        "end , END\n"
        "extra , IDENTIFIER\n");

    // Comparison operators are non-associative: exp -> simple-exp [ op simple-exp ].
    checkRejectedList(
        "error: chained comparison (a < b < c)",
        "if , IF\n"
        "a , IDENTIFIER\n"
        "< , LESSTHAN\n"
        "b , IDENTIFIER\n"
        "< , LESSTHAN\n"
        "c , IDENTIFIER\n"
        "then , THEN\n"
        "write , WRITE\n"
        "1 , NUMBER\n"
        "end , END\n");

    // Parenthesis errors and empty factor.
    checkRejectedList(
        "error: unclosed '('",
        "write , WRITE\n"
        "( , OPENBRACKET\n"
        "1 , NUMBER\n"
        "+ , PLUS\n"
        "2 , NUMBER\n");

    checkRejectedList(
        "error: extra ')'",
        "write , WRITE\n"
        "( , OPENBRACKET\n"
        "1 , NUMBER\n"
        ") , CLOSEDBRACKET\n"
        ") , CLOSEDBRACKET\n");

    checkRejectedList(
        "error: empty parentheses ()",
        "write , WRITE\n"
        "( , OPENBRACKET\n"
        ") , CLOSEDBRACKET\n");

    // Internal ERROR_TOKEN passed directly to parser is rejected cleanly.
    checkRejected("error: ERROR_TOKEN in token stream",
                  {{"read", TokenType::READ}, {"@", TokenType::ERROR_TOKEN}});

    // =========================================================================
    // 6. Tree Printer Helpers
    // =========================================================================
    {
        report("tree_printer: formatTree(nullptr) returns empty string",
               formatTree(nullptr).empty());

        ParseResult pr = parseList("read , READ\nx , IDENTIFIER\n");
        std::ostringstream oss;
        printTree(pr.root, oss);
        report("tree_printer: printTree writes to stream",
               pr.ok && oss.str() == "Read: x\n");
        freeTree(pr.root);
    }

    std::cout << (failures == 0
                      ? "\nAll parser tests passed.\n"
                      : "\n" + std::to_string(failures) + " test(s) failed.\n");
    return failures == 0 ? 0 : 1;
}


 