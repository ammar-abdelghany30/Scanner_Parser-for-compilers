#include "tokens.h"
#include <cctype>
#include <map>

std::string typeToString(TokenType type) {
    switch (type) {
        case TokenType::SEMICOLON:     return "SEMICOLON";
        case TokenType::IF:            return "IF";
        case TokenType::ELSE:          return "ELSE";
        case TokenType::THEN:          return "THEN";
        case TokenType::END:           return "END";
        case TokenType::REPEAT:        return "REPEAT";
        case TokenType::UNTIL:         return "UNTIL";
        case TokenType::IDENTIFIER:    return "IDENTIFIER";
        case TokenType::ASSIGN:        return "ASSIGN";
        case TokenType::READ:          return "READ";
        case TokenType::WRITE:         return "WRITE";
        case TokenType::LESSTHAN:      return "LESSTHAN";
        case TokenType::EQUAL:         return "EQUAL";
        case TokenType::PLUS:          return "PLUS";
        case TokenType::MINUS:         return "MINUS";
        case TokenType::MULT:          return "MULT";
        case TokenType::DIV:           return "DIV";
        case TokenType::OPENBRACKET:   return "OPENBRACKET";
        case TokenType::CLOSEDBRACKET: return "CLOSEDBRACKET";
        case TokenType::NUMBER:        return "NUMBER";
        case TokenType::END_OF_FILE:   return "END_OF_FILE";
        case TokenType::ERROR_TOKEN:   return "ERROR_TOKEN";
    }
    return "UNKNOWN";
}

bool stringToType(const std::string& name, TokenType& out) {
    static const std::map<std::string, TokenType> types = {
        {"SEMICOLON",     TokenType::SEMICOLON},
        {"IF",            TokenType::IF},
        {"ELSE",          TokenType::ELSE},
        {"THEN",          TokenType::THEN},
        {"END",           TokenType::END},
        {"REPEAT",        TokenType::REPEAT},
        {"UNTIL",         TokenType::UNTIL},
        {"IDENTIFIER",    TokenType::IDENTIFIER},
        {"ASSIGN",        TokenType::ASSIGN},
        {"READ",          TokenType::READ},
        {"WRITE",         TokenType::WRITE},
        {"LESSTHAN",      TokenType::LESSTHAN},
        {"EQUAL",         TokenType::EQUAL},
        {"PLUS",          TokenType::PLUS},
        {"MINUS",         TokenType::MINUS},
        {"MULT",          TokenType::MULT},
        {"DIV",           TokenType::DIV},
        {"OPENBRACKET",   TokenType::OPENBRACKET},
        {"CLOSEDBRACKET", TokenType::CLOSEDBRACKET},
        {"NUMBER",        TokenType::NUMBER}
    };

    auto it = types.find(name);
    if (it == types.end()) return false;
    out = it->second;
    return true;
}

TokenType lookupKeyword(const std::string& word) {
    std::string lower = word;
    for (char& ch : lower)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    static const std::map<std::string, TokenType> keywords = {
        {"if",     TokenType::IF},
        {"else",   TokenType::ELSE},
        {"then",   TokenType::THEN},
        {"end",    TokenType::END},
        {"repeat", TokenType::REPEAT},
        {"until",  TokenType::UNTIL},
        {"read",   TokenType::READ},
        {"write",  TokenType::WRITE}
    };

    auto it = keywords.find(lower);
    if (it != keywords.end()) {
        return it->second;
    }
    return TokenType::IDENTIFIER;
}