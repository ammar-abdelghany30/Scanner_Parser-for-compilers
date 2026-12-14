#include "token_reader.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace {

std::string trim(const std::string& text) {
    const auto first = std::find_if_not(text.begin(), text.end(),
        [](unsigned char ch) { return std::isspace(ch) != 0; });
    const auto last = std::find_if_not(text.rbegin(), text.rend(),
        [](unsigned char ch) { return std::isspace(ch) != 0; }).base();
    return first < last ? std::string(first, last) : std::string();
}

bool isAllDigits(const std::string& text) {
    if (text.empty()) return false;
    return std::all_of(text.begin(), text.end(),
        [](unsigned char ch) { return std::isdigit(ch) != 0; });
}

bool isAllLetters(const std::string& text) {
    if (text.empty()) return false;
    return std::all_of(text.begin(), text.end(),
        [](unsigned char ch) { return std::isalpha(ch) != 0; });
}

// Does the text fit the token type? These are the same rules the scanner follows.
bool valueMatchesType(const std::string& value, TokenType type) {
    switch (type) {
        case TokenType::NUMBER:
            return isAllDigits(value);
        case TokenType::IDENTIFIER:
            // letters only, and not a reserved word
            return isAllLetters(value) && lookupKeyword(value) == TokenType::IDENTIFIER;
        case TokenType::IF:
        case TokenType::ELSE:
        case TokenType::THEN:
        case TokenType::END:
        case TokenType::REPEAT:
        case TokenType::UNTIL:
        case TokenType::READ:
        case TokenType::WRITE:
            // the word itself, in any letter case ("If" is accepted for IF)
            return lookupKeyword(value) == type;
        case TokenType::SEMICOLON:     return value == ";";
        case TokenType::ASSIGN:        return value == ":=";
        case TokenType::LESSTHAN:      return value == "<";
        case TokenType::EQUAL:         return value == "=";
        case TokenType::PLUS:          return value == "+";
        case TokenType::MINUS:         return value == "-";
        case TokenType::MULT:          return value == "*";
        case TokenType::DIV:           return value == "/";
        case TokenType::OPENBRACKET:   return value == "(";
        case TokenType::CLOSEDBRACKET: return value == ")";
        case TokenType::END_OF_FILE:
        case TokenType::ERROR_TOKEN:
            return false;
    }
    return false;
}

} // namespace

TokenReadResult readTokenList(const std::string& text) {
    TokenReadResult result;

    // A UTF-16 file (for example one created with ">" in Windows PowerShell 5)
    // cannot be read as plain text, so say so instead of reporting garbage.
    if (text.size() >= 2) {
        const unsigned char b0 = static_cast<unsigned char>(text[0]);
        const unsigned char b1 = static_cast<unsigned char>(text[1]);
        if ((b0 == 0xFF && b1 == 0xFE) || (b0 == 0xFE && b1 == 0xFF)) {
            result.errors.push_back(
                "Line 1: the file is UTF-16 encoded. Save it as UTF-8 text and load it again.");
            return result;
        }
    }

    // Drop a UTF-8 byte order mark (EF BB BF) so it does not end up inside the first value.
    std::string body = text;
    if (body.size() >= 3 &&
        static_cast<unsigned char>(body[0]) == 0xEF &&
        static_cast<unsigned char>(body[1]) == 0xBB &&
        static_cast<unsigned char>(body[2]) == 0xBF) {
        body.erase(0, 3);
    }

    std::istringstream input(body);
    std::string line;
    int lineNumber = 0;

    while (std::getline(input, line)) {
        ++lineNumber;
        if (trim(line).empty()) {
            continue;
        }

        const size_t comma = line.find(',');
        if (comma == std::string::npos) {
            result.errors.push_back(
                "Line " + std::to_string(lineNumber) + ": missing comma.");
            continue;
        }

        const std::string value = trim(line.substr(0, comma));
        const std::string typeName = trim(line.substr(comma + 1));

        if (value.empty()) {
            result.errors.push_back(
                "Line " + std::to_string(lineNumber) + ": missing token value.");
            continue;
        }
        if (typeName.empty()) {
            result.errors.push_back(
                "Line " + std::to_string(lineNumber) + ": missing token type.");
            continue;
        }

        TokenType type{};
        if (!stringToType(typeName, type)) {
            result.errors.push_back(
                "Line " + std::to_string(lineNumber) +
                ": unknown token type '" + typeName + "'.");
            continue;
        }

        if (!valueMatchesType(value, type)) {
            result.errors.push_back(
                "Line " + std::to_string(lineNumber) +
                ": value '" + value + "' does not match type " + typeName + ".");
            continue;
        }

        result.tokens.push_back({value, type});
    }

    return result;
}