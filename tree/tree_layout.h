#ifndef TREE_LAYOUT_H
#define TREE_LAYOUT_H

#include "../common/ast.h"

struct TreePoint {
    int x;
    int y;
};

// Recomputes the positions for a tree. Coordinates are relative to its origin.
void layoutTree(const TreeNode* root);

// Returns false when node is null or has not been laid out.
bool getTreeNodePosition(const TreeNode* node, TreePoint& position);

// Reports the minimum canvas size needed to draw the current layout.
void getTreeSize(const TreeNode* root, int& width, int& height);

#endif
