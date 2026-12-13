#include "tree_layout.h"

#include <algorithm>
#include <unordered_map>

namespace {
constexpr int kNodeWidth = 130;
constexpr int kNodeHeight = 48;
constexpr int kHorizontalGap = 18;
constexpr int kVerticalGap = 40;
constexpr int kMargin = 24;

std::unordered_map<const TreeNode*, TreePoint> g_positions;
std::unordered_map<const TreeNode*, int> g_subtreeWidths;
int g_width = 0;
int g_height = 0;

int measureNode(const TreeNode* node);

int measureSequence(const TreeNode* sequence) {
    int width = 0;
    for (const TreeNode* node = sequence; node; node = node->sibling) {
        if (width > 0) width += kHorizontalGap;
        width += measureNode(node);
    }
    return width;
}

int measureNode(const TreeNode* node) {
    int childrenWidth = 0;
    for (const TreeNode* child : node->child) {
        if (!child) continue;
        if (childrenWidth > 0) childrenWidth += kHorizontalGap;
        childrenWidth += measureSequence(child);
    }
    const int width = std::max(kNodeWidth, childrenWidth);
    g_subtreeWidths[node] = width;
    return width;
}

void placeSequence(const TreeNode* sequence, int depth, int left) {
    for (const TreeNode* node = sequence; node; node = node->sibling) {
        const int subtreeWidth = g_subtreeWidths[node];
        int childrenWidth = 0;
        for (const TreeNode* child : node->child) {
            if (!child) continue;
            if (childrenWidth > 0) childrenWidth += kHorizontalGap;
            childrenWidth += measureSequence(child);
        }

        int childLeft = left + (subtreeWidth - childrenWidth) / 2;
        for (const TreeNode* child : node->child) {
            if (!child) continue;
            placeSequence(child, depth + 1, childLeft);
            childLeft += measureSequence(child) + kHorizontalGap;
        }

        const int x = left + (subtreeWidth - kNodeWidth) / 2;
        const int y = kMargin + depth * (kNodeHeight + kVerticalGap);
        g_positions[node] = {x, y};
        g_width = std::max(g_width, x + kNodeWidth + kMargin);
        g_height = std::max(g_height, y + kNodeHeight + kMargin);
        left += subtreeWidth + kHorizontalGap;
    }
}
}

void layoutTree(const TreeNode* root) {
    g_positions.clear();
    g_subtreeWidths.clear();
    g_width = g_height = 0;
    if (root) {
        measureSequence(root);
        placeSequence(root, 0, kMargin);
    }
}

bool getTreeNodePosition(const TreeNode* node, TreePoint& position) {
    const auto found = g_positions.find(node);
    if (!node || found == g_positions.end()) return false;
    position = found->second;
    return true;
}

void getTreeSize(const TreeNode* root, int& width, int& height) {
    if (root && g_positions.find(root) == g_positions.end()) layoutTree(root);
    width = g_width;
    height = g_height;
}
