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

void writeIndented(const TreeNode* node, int indent, std::ostringstream& out) {
    for (const TreeNode* cur = node; cur != nullptr; cur = cur->sibling) {
        for (int i = 0; i < indent; ++i) {
            out << "  ";
        }
        out << formatNodeLine(cur) << '\n';
        for (const TreeNode* child : cur->child) {
            if (child != nullptr) {
                writeIndented(child, indent + 1, out);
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
