#include "tree_layout.h"

#include <algorithm>
#include <unordered_map>

namespace {
constexpr int kNodeWidth = 130;
constexpr int kNodeHeight = 48;
constexpr int kHorizontalGap = 38;
constexpr int kVerticalGap = 80;
constexpr int kMargin = 24;

std::unordered_map<const TreeNode*, TreePoint> g_positions;
int g_width = 0;
int g_height = 0;
int g_nextLeafX = kMargin;

void placeSequence(const TreeNode* sequence, int depth) {
    for (const TreeNode* node = sequence; node; node = node->sibling) {
        int firstChildX = -1;
        int lastChildX = -1;
        for (const TreeNode* child : node->child) {
            if (!child) continue;
            const int before = g_nextLeafX;
            placeSequence(child, depth + 1);
            if (firstChildX < 0) firstChildX = before;
            lastChildX = g_nextLeafX - kHorizontalGap;
        }

        int x;
        if (firstChildX >= 0) {
            x = (firstChildX + lastChildX) / 2;
            // Keep the parent centered over its children without making it
            // collide with preceding nodes in the same sequence.
            x = std::max(x, g_nextLeafX);
            g_nextLeafX = x + kNodeWidth + kHorizontalGap;
        } else {
            x = g_nextLeafX;
            g_nextLeafX += kNodeWidth + kHorizontalGap;
        }

        const int y = kMargin + depth * (kNodeHeight + kVerticalGap);
        g_positions[node] = {x, y};
        g_width = std::max(g_width, x + kNodeWidth + kMargin);
        g_height = std::max(g_height, y + kNodeHeight + kMargin);
    }
}
}

void layoutTree(const TreeNode* root) {
    g_positions.clear();
    g_width = g_height = 0;
    g_nextLeafX = kMargin;
    if (root) placeSequence(root, 0);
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
