#include "tree_printer.h"

#include <sstream>

namespace {

std::string formatNodeLine(const TreeNode* node) {
    switch (node->kind) {
        case NodeKind::READ:   return "Read: " + node->label;
        case NodeKind::ASSIGN: return "Assign to: " + node->label;
        case NodeKind::IF:     return "If";
        case NodeKind::REPEAT: return "Repeat";
        case NodeKind::WRITE:  return "Write";
        case NodeKind::OP:     return "Op: " + node->label;
        case NodeKind::CONST:  return "Const: " + node->label;
        case NodeKind::ID:     return "Id: " + node->label;
    }
    return "Unknown";
}

void writeIndented(const TreeNode* node, int indent, std::ostringstream& out);

void writeSpaces(int indent, std::ostringstream& out) {
    for (int i = 0; i < indent; ++i) {
        out << "  ";
    }
}

// Prints "Heading:" and then the part below it, one level deeper.
void writePart(const TreeNode* part, const char* heading, int indent,
               std::ostringstream& out) {
    if (part == nullptr) {
        return;
    }
    writeSpaces(indent, out);
    out << heading << ":\n";
    writeIndented(part, indent + 1, out);
}

void writeIndented(const TreeNode* node, int indent, std::ostringstream& out) {
    for (const TreeNode* cur = node; cur != nullptr; cur = cur->sibling) {
        writeSpaces(indent, out);
        out << formatNodeLine(cur) << '\n';

        if (cur->kind == NodeKind::IF) {
            writePart(cur->child[0], "Test", indent + 1, out);
            writePart(cur->child[1], "Then", indent + 1, out);
            writePart(cur->child[2], "Else", indent + 1, out);
        } else if (cur->kind == NodeKind::REPEAT) {
            writePart(cur->child[0], "Body", indent + 1, out);
            writePart(cur->child[1], "Until", indent + 1, out);
        } else {
            for (const TreeNode* child : cur->child) {
                if (child != nullptr) {
                    writeIndented(child, indent + 1, out);
                }
            }
        }
    }
}

} // namespace

std::string formatTree(const TreeNode* root) {
    std::ostringstream out;
    writeIndented(root, 0, out);
    return out.str();
}

void printTree(const TreeNode* root, std::ostream& os) {
    os << formatTree(root);
}