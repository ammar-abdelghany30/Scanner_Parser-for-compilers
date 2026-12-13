#include "tree_draw.h"

#include "tree_layout.h"

#include <string>

namespace {
constexpr int kNodeWidth = 130;
constexpr int kNodeHeight = 48;

std::string nodeText(const TreeNode* node) {
    switch (node->kind) {
    case NodeKind::READ: return "READ " + node->label;
    case NodeKind::ASSIGN: return "ASSIGN " + node->label;
    case NodeKind::IF: return "IF";
    case NodeKind::REPEAT: return "REPEAT";
    case NodeKind::WRITE: return "WRITE";
    case NodeKind::OP:
    case NodeKind::CONST:
    case NodeKind::ID: return node->label;
    }
    return std::string();
}

void drawEdges(HDC dc, const TreeNode* sequence) {
    for (const TreeNode* node = sequence; node; node = node->sibling) {
        TreePoint parent{};
        if (!getTreeNodePosition(node, parent)) continue;
        for (const TreeNode* child : node->child) {
            if (!child) continue;
            TreePoint childPoint{};
            if (getTreeNodePosition(child, childPoint)) {
                MoveToEx(dc, parent.x + kNodeWidth / 2,
                         parent.y + kNodeHeight, nullptr);
                LineTo(dc, childPoint.x + kNodeWidth / 2, childPoint.y);
            }
            drawEdges(dc, child);
        }
        if (node->sibling) {
            TreePoint next{};
            if (getTreeNodePosition(node->sibling, next)) {
                MoveToEx(dc, parent.x + kNodeWidth, parent.y + kNodeHeight / 2,
                         nullptr);
                LineTo(dc, next.x, next.y + kNodeHeight / 2);
            }
        }
    }
}

void drawNodes(HDC dc, const TreeNode* sequence) {
    for (const TreeNode* node = sequence; node; node = node->sibling) {
        TreePoint point{};
        if (getTreeNodePosition(node, point)) {
            RECT bounds{point.x, point.y, point.x + kNodeWidth,
                        point.y + kNodeHeight};
            if (isStatement(node->kind)) Rectangle(dc, bounds.left, bounds.top,
                                                    bounds.right, bounds.bottom);
            else Ellipse(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);

            const std::string label = nodeText(node);
            SetBkMode(dc, TRANSPARENT);
            DrawTextA(dc, label.c_str(), static_cast<int>(label.size()), &bounds,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        for (const TreeNode* child : node->child) {
            if (child) drawNodes(dc, child);
        }
    }
}
}

void drawTree(HDC dc, const TreeNode* root, int originX, int originY) {
    if (!dc || !root) return;
    int width = 0;
    int height = 0;
    getTreeSize(root, width, height);
    (void)width;
    (void)height;
    const int saved = SaveDC(dc);
    SetMapMode(dc, MM_TEXT);
    SetViewportOrgEx(dc, originX, originY, nullptr);
    drawEdges(dc, root);
    drawNodes(dc, root);
    if (saved != 0) RestoreDC(dc, saved);
}
