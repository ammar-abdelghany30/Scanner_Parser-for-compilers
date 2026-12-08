#ifndef PARSER_H
#define PARSER_H

#include <cstddef>
#include <string>
#include <vector>

#include "../common/ast.h"
#include "../common/tokens.h"

struct ParseResult {
    bool ok = false;
    TreeNode* root = nullptr;
    std::string error;
};

// Recursive-descent parser for the TINY language following the EBNF grammar.
// Builds the TreeNode syntax tree on the fly and frees partial nodes on error.
class Parser {
public:
    explicit Parser(std::vector<Token> tokens);
    ~Parser();

    Parser(const Parser&) = delete;
    Parser& operator=(const Parser&) = delete;

    // Parses the token stream as a TINY program and returns the verdict + AST.
    ParseResult parse();

private:
    std::vector<Token> tokens_;
    size_t pos_ = 0;
    std::vector<TreeNode*> allocated_;
    bool released_ = false;

    // EBNF grammar rules (one function per non-terminal)
    TreeNode* program();
    TreeNode* stmtSequence();
    TreeNode* statement();
    TreeNode* ifStmt();
    TreeNode* repeatStmt();
    TreeNode* assignStmt();
    TreeNode* readStmt();
    TreeNode* writeStmt();
    TreeNode* exp();
    TreeNode* simpleExp();
    TreeNode* term();
    TreeNode* factor();

    // Token navigation and matching helpers
    bool atEnd() const;
    const Token& peek() const;
    bool check(TokenType type) const;
    bool match(TokenType type);
    const Token& advance();
    const Token& consume(TokenType type, const char* expected);
    [[noreturn]] void fail(const std::string& expected) const;

    TreeNode* makeNode(NodeKind kind, const std::string& label = "");
    void cleanupAllocated();
};

// Parses a token list and returns {ok, root, error}.
// Caller owns result.root when result.ok is true and must call freeTree(root).
ParseResult parseTokens(const std::vector<Token>& tokens);

#endif
