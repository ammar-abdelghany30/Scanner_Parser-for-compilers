#ifndef TOKEN_READER_H
#define TOKEN_READER_H

#include <string>
#include <vector>

#include "../common/tokens.h"

struct TokenReadResult {
    std::vector<Token> tokens;
    std::vector<std::string> errors;
};

// Parses "value , TYPE" lines (skipping blank lines) into a token list.
// Tolerates extra or missing spaces around the comma; rejects missing commas,
// empty values, and unknown or internal token types with line numbers.
TokenReadResult readTokenList(const std::string& text);

#endif
