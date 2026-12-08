#ifndef TREE_PRINTER_H
#define TREE_PRINTER_H

#include <iostream>
#include <string>

#include "../common/ast.h"

// Formats the AST as indented text (two spaces per nesting level).
// Sibling statements appear at the same indentation level.
std::string formatTree(const TreeNode* root);

// Writes the formatted AST to the given output stream.
void printTree(const TreeNode* root, std::ostream& os = std::cout);

#endif
