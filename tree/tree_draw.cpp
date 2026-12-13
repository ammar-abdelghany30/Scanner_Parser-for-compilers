#include "tree_draw.h"

#include "tree_layout.h"

#include <cmath>
#include <string>

namespace {
constexpr int kNodeWidth = 130;
constexpr int kNodeHeight = 48;

std::string nodeText(const TreeNode* node) {
    switch (node->kind) {
    case NodeKind::READ: return "read " + node->label;
    case NodeKind::ASSIGN: return node->label + " :=";
    case NodeKind::IF: return "if";
    case NodeKind::REPEAT: return "repeat";
    case NodeKind::WRITE: return "write";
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

void drawNodes(HDC dc, const TreeNode* sequence, int originX, int originY,
               float scale) {
    for (const TreeNode* node = sequence; node; node = node->sibling) {
        TreePoint point{};
        if (getTreeNodePosition(node, point)) {
            RECT bounds{point.x, point.y, point.x + kNodeWidth,
                        point.y + kNodeHeight};
            if (isStatement(node->kind)) Rectangle(dc, bounds.left, bounds.top,
                                                    bounds.right, bounds.bottom);
            else Ellipse(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);

            const std::string label = nodeText(node);
            const int saved = SaveDC(dc);
            if (saved != 0) {
                XFORM identity{};
                identity.eM11 = 1.0f;
                identity.eM22 = 1.0f;
                if (SetWorldTransform(dc, &identity)) {
                    RECT textBounds{
                        static_cast<LONG>(std::lround(originX + point.x * scale)),
                        static_cast<LONG>(std::lround(originY + point.y * scale)),
                        static_cast<LONG>(std::lround(
                            originX + (point.x + kNodeWidth) * scale)),
                        static_cast<LONG>(std::lround(
                            originY + (point.y + kNodeHeight) * scale))
                    };
                    SetBkMode(dc, TRANSPARENT);
                    DrawTextA(dc, label.c_str(), static_cast<int>(label.size()),
                              &textBounds,
                              DT_CENTER | DT_VCENTER | DT_SINGLELINE |
                                  DT_END_ELLIPSIS | DT_NOPREFIX);
                }
                RestoreDC(dc, saved);
            }
        }
        for (const TreeNode* child : node->child) {
            if (child) drawNodes(dc, child, originX, originY, scale);
        }
    }
}
}

void drawTree(HDC dc, const TreeNode* root, int originX, int originY,
              float scale) {
    if (!dc || !root) return;
    int width = 0;
    int height = 0;
    getTreeSize(root, width, height);
    (void)width;
    (void)height;
    const int saved = SaveDC(dc);
    if (saved == 0) return;
    SetMapMode(dc, MM_TEXT);
    if (SetGraphicsMode(dc, GM_ADVANCED) == 0) {
        RestoreDC(dc, saved);
        return;
    }
    XFORM transform{};
    transform.eM11 = scale;
    transform.eM22 = scale;
    transform.eDx = static_cast<FLOAT>(originX);
    transform.eDy = static_cast<FLOAT>(originY);
    if (!SetWorldTransform(dc, &transform)) {
        RestoreDC(dc, saved);
        return;
    }
    HFONT textFont = CreateFontA(
        -MulDiv(9, GetDeviceCaps(dc, LOGPIXELSY), 72),
        0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    HGDIOBJ oldFont = textFont ? SelectObject(dc, textFont) : nullptr;
    drawEdges(dc, root);
    drawNodes(dc, root, originX, originY, scale);
    if (textFont) {
        if (oldFont && oldFont != HGDI_ERROR) SelectObject(dc, oldFont);
        DeleteObject(textFont);
    }
    RestoreDC(dc, saved);
}
