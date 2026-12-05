#ifndef TOKENS_H
#define TOKENS_H

#include <string>

enum class TokenType {
    SEMICOLON, IF, ELSE, THEN, END, REPEAT, UNTIL,
    IDENTIFIER, ASSIGN, READ, WRITE,
    LESSTHAN, EQUAL, PLUS, MINUS, MULT, DIV,
    OPENBRACKET, CLOSEDBRACKET, NUMBER,
    END_OF_FILE,   // internal: tells the caller the input is finished
    ERROR_TOKEN    // internal: bad character, reported as a warning only
};

struct Token {
    std::string value;   // exact text, e.g. ":=" or "abc"
    TokenType type;
};

// "IDENTIFIER" for TokenType::IDENTIFIER, etc.
std::string typeToString(TokenType type);

// The reverse: "IDENTIFIER" -> TokenType::IDENTIFIER. Case-sensitive.
// Returns false (and leaves 'out' untouched) if the name is not a real token type.
// END_OF_FILE and ERROR_TOKEN are internal, so they are rejected too.
bool stringToType(const std::string& name, TokenType& out);

// Returns the keyword's type, or IDENTIFIER if the word is not a keyword.
TokenType lookupKeyword(const std::string& word);

#endif