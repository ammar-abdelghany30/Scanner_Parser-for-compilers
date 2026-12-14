#include "parser.h"

#include <stdexcept>
#include <utility>

namespace {

class ParseError : public std::runtime_error {
public:
    explicit ParseError(const std::string& message)
        : std::runtime_error(message) {}
};

} // namespace

Parser::Parser(std::vector<Token> tokens)
    : tokens_(std::move(tokens)) {}

Parser::~Parser() {
    if (!released_) {
        cleanupAllocated();
    }
}

void Parser::cleanupAllocated() {
    for (TreeNode* node : allocated_) {
        delete node;
    }
    allocated_.clear();
}

ParseResult Parser::parse() {
    pos_ = 0;
    released_ = false;
    cleanupAllocated();

    try {
        TreeNode* root = program();
        released_ = true;
        allocated_.clear();
        return {true, root, ""};
    } catch (const ParseError& err) {
        cleanupAllocated();
        return {false, nullptr, err.what()};
    }
}

bool Parser::atEnd() const {
    return pos_ >= tokens_.size() || tokens_[pos_].type == TokenType::END_OF_FILE;
}

const Token& Parser::peek() const {
    return tokens_[pos_];
}

bool Parser::check(TokenType type) const {
    return !atEnd() && peek().type == type;
}

bool Parser::match(TokenType type) {
    if (!check(type)) {
        return false;
    }
    ++pos_;
    return true;
}

const Token& Parser::advance() {
    return tokens_[pos_++];
}

const Token& Parser::consume(TokenType type, const char* expected) {
    if (!check(type)) {
        fail(expected);
    }
    return advance();
}

void Parser::fail(const std::string& expected) const {
    if (pos_ == 0 && atEnd()) {
        throw ParseError("empty input: expected " + expected);
    }

    std::string message = "token " + std::to_string(pos_ + 1) +
                          ": expected " + expected + ", found ";
    if (atEnd()) {
        message += "end of input";
    } else {
        const Token& token = peek();
        message += "'" + token.value + "' (" + typeToString(token.type) + ")";
    }
    throw ParseError(message);
}

TreeNode* Parser::makeNode(NodeKind kind, const std::string& label) {
    TreeNode* node = new TreeNode(kind, label);
    allocated_.push_back(node);
    return node;
}

// program -> stmt-sequence
TreeNode* Parser::program() {
    TreeNode* root = stmtSequence();
    if (!atEnd()) {
        fail("end of input");
    }
    return root;
}

// stmt-sequence -> statement { ';' statement }
TreeNode* Parser::stmtSequence() {
    TreeNode* first = statement();
    TreeNode* last = first;
    while (match(TokenType::SEMICOLON)) {
        last->sibling = statement();
        last = last->sibling;
    }
    return first;
}

// statement -> if-stmt | repeat-stmt | assign-stmt | read-stmt | write-stmt
TreeNode* Parser::statement() {
    if (check(TokenType::IF))         return ifStmt();
    if (check(TokenType::REPEAT))     return repeatStmt();
    if (check(TokenType::IDENTIFIER)) return assignStmt();
    if (check(TokenType::READ))       return readStmt();
    if (check(TokenType::WRITE))      return writeStmt();
    fail("a statement");
}

// if-stmt -> 'if' exp 'then' stmt-sequence [ 'else' stmt-sequence ] 'end'
TreeNode* Parser::ifStmt() {
    consume(TokenType::IF, "'if'");
    TreeNode* node = makeNode(NodeKind::IF);
    node->child[0] = exp();
    consume(TokenType::THEN, "'then'");
    node->child[1] = stmtSequence();
    if (match(TokenType::ELSE)) {
        node->child[2] = stmtSequence();
    }
    consume(TokenType::END, "'end'");
    return node;
}

// repeat-stmt -> 'repeat' stmt-sequence 'until' exp
TreeNode* Parser::repeatStmt() {
    consume(TokenType::REPEAT, "'repeat'");
    TreeNode* node = makeNode(NodeKind::REPEAT);
    node->child[0] = stmtSequence();
    consume(TokenType::UNTIL, "'until'");
    node->child[1] = exp();
    return node;
}

// assign-stmt -> identifier ':=' exp
TreeNode* Parser::assignStmt() {
    const std::string name = consume(TokenType::IDENTIFIER, "identifier").value;
    consume(TokenType::ASSIGN, "':='");
    TreeNode* node = makeNode(NodeKind::ASSIGN, name);
    node->child[0] = exp();
    return node;
}

// read-stmt -> 'read' identifier
TreeNode* Parser::readStmt() {
    consume(TokenType::READ, "'read'");
    const std::string name = consume(TokenType::IDENTIFIER, "identifier").value;
    return makeNode(NodeKind::READ, name);
}

// write-stmt -> 'write' exp
TreeNode* Parser::writeStmt() {
    consume(TokenType::WRITE, "'write'");
    TreeNode* node = makeNode(NodeKind::WRITE);
    node->child[0] = exp();
    return node;
}

// exp -> simple-exp [ ( '<' | '=' ) simple-exp ]
TreeNode* Parser::exp() {
    TreeNode* left = simpleExp();
    if (check(TokenType::LESSTHAN) || check(TokenType::EQUAL)) {
        const TokenType op = advance().type;
        TreeNode* node = makeNode(
            NodeKind::OP, op == TokenType::LESSTHAN ? "<" : "=");
        node->child[0] = left;
        node->child[1] = simpleExp();
        left = node;
    }
    return left;
}

// simple-exp -> term { ( '+' | '-' ) term }
TreeNode* Parser::simpleExp() {
    TreeNode* left = term();
    while (check(TokenType::PLUS) || check(TokenType::MINUS)) {
        const TokenType op = advance().type;
        TreeNode* node = makeNode(
            NodeKind::OP, op == TokenType::PLUS ? "+" : "-");
        node->child[0] = left;
        node->child[1] = term();
        left = node;
    }
    return left;
}

// term -> factor { ( '*' | '/' ) factor }
TreeNode* Parser::term() {
    TreeNode* left = factor();
    while (check(TokenType::MULT) || check(TokenType::DIV)) {
        const TokenType op = advance().type;
        TreeNode* node = makeNode(
            NodeKind::OP, op == TokenType::MULT ? "*" : "/");
        node->child[0] = left;
        node->child[1] = factor();
        left = node;
    }
    return left;
}

// factor -> '(' exp ')' | number | identifier
TreeNode* Parser::factor() {
    if (match(TokenType::OPENBRACKET)) {
        TreeNode* inner = exp();
        consume(TokenType::CLOSEDBRACKET, "')'");
        return inner;
    }
    if (check(TokenType::NUMBER)) {
        return makeNode(NodeKind::CONST, advance().value);
    }
    if (check(TokenType::IDENTIFIER)) {
        return makeNode(NodeKind::ID, advance().value);
    }
    fail("a number, an identifier or '('");
}

ParseResult parseTokens(const std::vector<Token>& tokens) {
    Parser parser(tokens);
    return parser.parse();
}
