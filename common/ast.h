#ifndef AST_H
#define AST_H

#include <string>

// Statements are drawn as rectangles, expressions as ellipses.
enum class NodeKind { READ, ASSIGN, IF, REPEAT, WRITE, OP, CONST, ID };

// Where each kind keeps its parts:
//   READ    label = variable name                   no children
//   ASSIGN  label = variable name                   child[0] = the expression
//   WRITE   (no label)                              child[0] = the expression
//   IF      (no label)   child[0] = test, child[1] = then-part, child[2] = else-part (or null)
//   REPEAT  (no label)   child[0] = body,            child[1] = test
//   OP      label = "<", "=", "+", "-", "*", "/"    child[0], child[1] = the two operands
//   CONST   label = "12"                            no children
//   ID      label = "x"                             no children
// A "part" that holds several statements is a chain linked by 'sibling'.
struct TreeNode {
    NodeKind    kind;
    std::string label;
    TreeNode*   child[3] = {nullptr, nullptr, nullptr};
    TreeNode*   sibling  = nullptr;      // the next statement in the same sequence

    explicit TreeNode(NodeKind k, const std::string& text = "")
        : kind(k), label(text) {}
};

// True for statement nodes (rectangles), false for expression nodes (ellipses).
inline bool isStatement(NodeKind k) {
    return k == NodeKind::READ || k == NodeKind::ASSIGN || k == NodeKind::IF ||
           k == NodeKind::REPEAT || k == NodeKind::WRITE;
}

// Deletes a node, all its children, and every sibling after it.
inline void freeTree(TreeNode* node) {
    while (node) {
        for (int i = 0; i < 3; ++i) freeTree(node->child[i]);
        TreeNode* next = node->sibling;
        delete node;
        node = next;
    }
}

#endif  