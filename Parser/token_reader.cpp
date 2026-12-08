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

} // namespace

TokenReadResult readTokenList(const std::string& text) {
    TokenReadResult result;
    std::istringstream input(text);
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

        result.tokens.push_back({value, type});
    }

    return result;
}
