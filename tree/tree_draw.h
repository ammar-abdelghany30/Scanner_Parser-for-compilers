#ifndef TREE_DRAW_H
#define TREE_DRAW_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
// Protect the project's TokenType enum from Win32 header macro collisions.
#define TokenType Win32TokenType
#include <windows.h>
#undef TokenType
#undef CONST

#include "../common/ast.h"

// Draws statement rectangles, expression ellipses, child connectors and
// sibling connectors with a device-coordinate origin and uniform scale.
void drawTree(HDC dc, const TreeNode* root, int originX = 0, int originY = 0,
              float scale = 1.0f);

#endif
