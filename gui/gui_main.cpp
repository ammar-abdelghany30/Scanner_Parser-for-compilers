#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
// Win32 headers use names that collide with the frozen project enums.
#define TokenType Win32TokenType
#include <windows.h>
#include <commdlg.h>
#undef TokenType
#undef CONST

#include "../Scanner/scanner.h"
#include "../common/ast.h"
#include "../common/tokens.h"
#include "../Parser/parser.h"
#include "../Parser/token_reader.h"
#include "../tree/tree_draw.h"
#include "../tree/tree_layout.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

// BACKEND ADAPTER
#ifdef USE_FAKE_BACKEND
struct TokenReadResult {
    std::vector<Token> tokens;
    std::vector<std::string> errors;
};

struct ParseResult {
    bool ok;
    TreeNode* root;
    std::string error;
};

namespace fake_backend_detail {

struct Point {
    int x;
    int y;
};

std::unordered_map<const TreeNode*, Point> positions;
int treeWidth = 0;
int treeHeight = 0;

std::string trim(const std::string& text) {
    const auto first = std::find_if_not(text.begin(), text.end(),
        [](unsigned char ch) { return std::isspace(ch) != 0; });
    const auto last = std::find_if_not(text.rbegin(), text.rend(),
        [](unsigned char ch) { return std::isspace(ch) != 0; }).base();
    return first < last ? std::string(first, last) : std::string();
}

class ParseFailure {
public:
    explicit ParseFailure(std::string message) : message_(std::move(message)) {}
    const std::string& message() const { return message_; }

private:
    std::string message_;
};

class FakeParser {
public:
    explicit FakeParser(const std::vector<Token>& tokens) : tokens_(tokens) {}

    ~FakeParser() {
        if (!released_) {
            for (TreeNode* node : allocated_) {
                delete node;
            }
        }
    }

    TreeNode* parse() {
        TreeNode* root = parseStatementSequence({});
        if (!atEnd()) {
            fail("end of input");
        }
        return root;
    }

    void release() { released_ = true; }

private:
    const std::vector<Token>& tokens_;
    size_t position_ = 0;
    std::vector<TreeNode*> allocated_;
    bool released_ = false;

    bool atEnd() const { return position_ >= tokens_.size(); }

    bool check(TokenType type) const {
        return !atEnd() && tokens_[position_].type == type;
    }

    bool checkAny(const std::vector<TokenType>& types) const {
        if (atEnd()) {
            return false;
        }
        for (TokenType type : types) {
            if (check(type)) {
                return true;
            }
        }
        return false;
    }

    const Token& consume(TokenType type, const char* expected) {
        if (!check(type)) {
            fail(expected);
        }
        return tokens_[position_++];
    }

    [[noreturn]] void fail(const std::string& expected) const {
        std::string message = "position " + std::to_string(position_ + 1) +
                              ": expected " + expected + ", found ";
        if (atEnd()) {
            message += "end of input";
        } else {
            const Token& token = tokens_[position_];
            message += "'" + token.value + "' (" + typeToString(token.type) + ")";
        }
        throw ParseFailure(std::move(message));
    }

    TreeNode* makeNode(NodeKind kind, const std::string& label = "") {
        auto node = std::make_unique<TreeNode>(kind, label);
        allocated_.push_back(node.get());
        return node.release();
    }

    TreeNode* parseStatementSequence(const std::vector<TokenType>& terminators) {
        if (atEnd() || checkAny(terminators)) {
            fail("statement");
        }

        TreeNode* first = parseStatement();
        TreeNode* last = first;
        while (check(TokenType::SEMICOLON)) {
            ++position_;
            if (atEnd() || checkAny(terminators)) {
                fail("statement after ';'");
            }
            last->sibling = parseStatement();
            last = last->sibling;
        }
        return first;
    }

    TreeNode* parseStatement() {
        if (check(TokenType::IF)) {
            return parseIf();
        }
        if (check(TokenType::REPEAT)) {
            return parseRepeat();
        }
        if (check(TokenType::IDENTIFIER)) {
            const std::string name = tokens_[position_++].value;
            consume(TokenType::ASSIGN, "':='");
            TreeNode* assignment = makeNode(NodeKind::ASSIGN, name);
            assignment->child[0] = parseExpression();
            return assignment;
        }
        if (check(TokenType::READ)) {
            ++position_;
            const Token& name = consume(TokenType::IDENTIFIER, "identifier");
            return makeNode(NodeKind::READ, name.value);
        }
        if (check(TokenType::WRITE)) {
            ++position_;
            TreeNode* write = makeNode(NodeKind::WRITE);
            write->child[0] = parseExpression();
            return write;
        }
        fail("statement");
    }

    TreeNode* parseIf() {
        ++position_;
        TreeNode* conditional = makeNode(NodeKind::IF);
        conditional->child[0] = parseExpression();
        consume(TokenType::THEN, "'then'");

        conditional->child[1] = parseStatementSequence(
            {TokenType::ELSE, TokenType::END});
        if (check(TokenType::ELSE)) {
            ++position_;
            conditional->child[2] =
                parseStatementSequence({TokenType::END});
        }
        consume(TokenType::END, "'end'");
        return conditional;
    }

    TreeNode* parseRepeat() {
        ++position_;
        TreeNode* repeat = makeNode(NodeKind::REPEAT);
        repeat->child[0] = parseStatementSequence({TokenType::UNTIL});
        consume(TokenType::UNTIL, "'until'");
        repeat->child[1] = parseExpression();
        return repeat;
    }

    TreeNode* parseExpression() {
        TreeNode* left = parseSimpleExpression();
        if (check(TokenType::LESSTHAN) || check(TokenType::EQUAL)) {
            const TokenType operation = tokens_[position_++].type;
            TreeNode* node = makeNode(
                NodeKind::OP,
                operation == TokenType::LESSTHAN ? "<" : "=");
            node->child[0] = left;
            node->child[1] = parseSimpleExpression();
            left = node;
        }
        return left;
    }

    TreeNode* parseSimpleExpression() {
        TreeNode* left = parseTerm();
        while (check(TokenType::PLUS) || check(TokenType::MINUS)) {
            const TokenType operation = tokens_[position_++].type;
            TreeNode* node = makeNode(
                NodeKind::OP, operation == TokenType::PLUS ? "+" : "-");
            node->child[0] = left;
            node->child[1] = parseTerm();
            left = node;
        }
        return left;
    }

    TreeNode* parseTerm() {
        TreeNode* left = parseFactor();
        while (check(TokenType::MULT) || check(TokenType::DIV)) {
            const TokenType operation = tokens_[position_++].type;
            TreeNode* node = makeNode(
                NodeKind::OP, operation == TokenType::MULT ? "*" : "/");
            node->child[0] = left;
            node->child[1] = parseFactor();
            left = node;
        }
        return left;
    }

    TreeNode* parseFactor() {
        if (check(TokenType::OPENBRACKET)) {
            ++position_;
            TreeNode* expression = parseExpression();
            consume(TokenType::CLOSEDBRACKET, "')'");
            return expression;
        }
        if (check(TokenType::NUMBER)) {
            const std::string value = tokens_[position_++].value;
            return makeNode(NodeKind::CONST, value);
        }
        if (check(TokenType::IDENTIFIER)) {
            const std::string name = tokens_[position_++].value;
            return makeNode(NodeKind::ID, name);
        }
        fail("expression factor");
    }
};

void assignPositions(const TreeNode* sequence, int depth,
                     std::vector<int>& nextAtDepth) {
    for (const TreeNode* node = sequence; node; node = node->sibling) {
        if (depth >= static_cast<int>(nextAtDepth.size())) {
            nextAtDepth.resize(static_cast<size_t>(depth + 1), 0);
        }
        const int x = 24 + nextAtDepth[static_cast<size_t>(depth)]++ * 180;
        const int y = 24 + depth * 128;
        positions[node] = {x, y};
        treeWidth = std::max(treeWidth, x + 150);
        treeHeight = std::max(treeHeight, y + 72);
        for (const TreeNode* child : node->child) {
            if (child) {
                assignPositions(child, depth + 1, nextAtDepth);
            }
        }
    }
}

void ensureLayout(const TreeNode* root) {
    if (root && positions.find(root) == positions.end()) {
        positions.clear();
        treeWidth = 0;
        treeHeight = 0;
        std::vector<int> nextAtDepth;
        assignPositions(root, 0, nextAtDepth);
    }
}

void nodeText(const TreeNode* node, std::string& label) {
    switch (node->kind) {
    case NodeKind::READ:
        label = "READ " + node->label;
        break;
    case NodeKind::ASSIGN:
        label = "ASSIGN " + node->label;
        break;
    case NodeKind::IF:
        label = "IF";
        break;
    case NodeKind::REPEAT:
        label = "REPEAT";
        break;
    case NodeKind::WRITE:
        label = "WRITE";
        break;
    case NodeKind::OP:
    case NodeKind::CONST:
    case NodeKind::ID:
        label = node->label;
        break;
    }
}

void drawEdges(HDC dc, const TreeNode* sequence) {
    for (const TreeNode* node = sequence; node; node = node->sibling) {
        const Point parent = positions[node];
        for (const TreeNode* child : node->child) {
            if (!child) {
                continue;
            }
            const Point childPoint = positions[child];
            MoveToEx(dc, parent.x + 65, parent.y + 48, nullptr);
            LineTo(dc, childPoint.x + 65, childPoint.y);
            drawEdges(dc, child);
        }
        if (node->sibling) {
            const Point next = positions[node->sibling];
            MoveToEx(dc, parent.x + 130, parent.y + 24, nullptr);
            LineTo(dc, next.x, next.y + 24);
        }
    }
}

void drawNodes(HDC dc, const TreeNode* sequence) {
    for (const TreeNode* node = sequence; node; node = node->sibling) {
        const Point point = positions[node];
        RECT bounds{point.x, point.y, point.x + 130, point.y + 48};
        if (isStatement(node->kind)) {
            Rectangle(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);
        } else {
            Ellipse(dc, bounds.left, bounds.top, bounds.right, bounds.bottom);
        }
        std::string label;
        nodeText(node, label);
        TextOutA(dc, point.x + 5, point.y + 16, label.c_str(),
                 static_cast<int>(label.size()));
        for (const TreeNode* child : node->child) {
            if (child) {
                drawNodes(dc, child);
            }
        }
    }
}

} // namespace fake_backend_detail

TokenReadResult readTokenList(const std::string& text) {
    TokenReadResult result;
    std::istringstream input(text);
    std::string line;
    int lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        const std::string trimmedLine = fake_backend_detail::trim(line);
        if (trimmedLine.empty()) {
            continue;
        }

        const size_t comma = line.find(',');
        if (comma == std::string::npos) {
            result.errors.push_back(
                "Line " + std::to_string(lineNumber) + ": missing comma.");
            continue;
        }

        const std::string value =
            fake_backend_detail::trim(line.substr(0, comma));
        const std::string typeName =
            fake_backend_detail::trim(line.substr(comma + 1));
        if (value.empty()) {
            result.errors.push_back(
                "Line " + std::to_string(lineNumber) + ": missing token value.");
            continue;
        }

        TokenType type;
        if (!stringToType(typeName, type)) {
            result.errors.push_back(
                "Line " + std::to_string(lineNumber) +
                ": unknown token type '" + typeName + "'.");
            continue;
        }
        result.tokens.push_back({value, type});
    }
    return result;
}

ParseResult parseTokens(const std::vector<Token>& tokens) {
    fake_backend_detail::FakeParser parser(tokens);
    try {
        TreeNode* root = parser.parse();
        parser.release();
        return {true, root, ""};
    } catch (const fake_backend_detail::ParseFailure& failure) {
        return {false, nullptr, failure.message()};
    }
}

void layoutTree(TreeNode* root) {
    fake_backend_detail::positions.clear();
    fake_backend_detail::treeWidth = 0;
    fake_backend_detail::treeHeight = 0;
    std::vector<int> nextAtDepth;
    if (root) {
        fake_backend_detail::assignPositions(root, 0, nextAtDepth);
    }
}

void getTreeSize(const TreeNode* root, int& width, int& height) {
    fake_backend_detail::ensureLayout(root);
    width = fake_backend_detail::treeWidth;
    height = fake_backend_detail::treeHeight;
}

void drawTree(HDC dc, const TreeNode* root, int originX, int originY) {
    if (!root) {
        return;
    }
    fake_backend_detail::ensureLayout(root);

    const int saved = SaveDC(dc);
    SetMapMode(dc, MM_TEXT);
    SetViewportOrgEx(dc, originX, originY, nullptr);
    fake_backend_detail::drawEdges(dc, root);
    fake_backend_detail::drawNodes(dc, root);
    RestoreDC(dc, saved);
}
#endif

namespace {

constexpr char kWindowClass[] = "TinyCompilerGuiWindow";
constexpr char kTreePanelClass[] = "TinyCompilerTreePanel";
constexpr char kWindowTitle[] = "TINY Scanner and Parser";

enum ControlId {
    kSourceModeId = 1001,
    kTokenListModeId,
    kLoadFileId,
    kInputEditId,
    kParseId,
    kVerdictId,
    kInvalidInputId,
    kSyntaxErrorId,
    kFileStatusId,
    kFileErrorId,
    kTreePanelId
};

enum class InputMode {
    SourceProgram,
    TokenList
};

struct Controls {
    HWND sourceMode = nullptr;
    HWND tokenListMode = nullptr;
    HWND loadFile = nullptr;
    HWND inputEdit = nullptr;
    HWND parse = nullptr;
    HWND verdict = nullptr;
    HWND invalidInput = nullptr;
    HWND syntaxError = nullptr;
    HWND fileStatus = nullptr;
    HWND fileError = nullptr;
    HWND treePanel = nullptr;
};

Controls g_controls;
HFONT g_font = nullptr;
InputMode g_inputMode = InputMode::SourceProgram;
TreeNode* g_treeRoot = nullptr;

void updateTreeScrollbars(HWND panel) {
    RECT client{};
    GetClientRect(panel, &client);
    int treeWidth = 0;
    int treeHeight = 0;
    if (g_treeRoot) {
        getTreeSize(g_treeRoot, treeWidth, treeHeight);
    }

    SCROLLINFO horizontal{};
    horizontal.cbSize = sizeof(horizontal);
    horizontal.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    horizontal.nMin = 0;
    horizontal.nMax = treeWidth > 0 ? treeWidth - 1 : 0;
    horizontal.nPage = static_cast<UINT>(client.right - client.left);
    horizontal.nPos = 0;
    SetScrollInfo(panel, SB_HORZ, &horizontal, TRUE);

    SCROLLINFO vertical{};
    vertical.cbSize = sizeof(vertical);
    vertical.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    vertical.nMin = 0;
    vertical.nMax = treeHeight > 0 ? treeHeight - 1 : 0;
    vertical.nPage = static_cast<UINT>(client.bottom - client.top);
    vertical.nPos = 0;
    SetScrollInfo(panel, SB_VERT, &vertical, TRUE);
}

void scrollTreePanel(HWND panel, int bar, int command, int trackPosition) {
    SCROLLINFO info{};
    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL;
    GetScrollInfo(panel, bar, &info);

    int position = info.nPos;
    const int maximum = std::max(
        info.nMin, info.nMax - static_cast<int>(info.nPage) + 1);
    switch (command) {
    case SB_LINELEFT:
        --position;
        break;
    case SB_LINERIGHT:
        ++position;
        break;
    case SB_PAGELEFT:
        position -= static_cast<int>(info.nPage);
        break;
    case SB_PAGERIGHT:
        position += static_cast<int>(info.nPage);
        break;
    case SB_THUMBPOSITION:
    case SB_THUMBTRACK:
        position = trackPosition;
        break;
    case SB_LEFT:
        position = info.nMin;
        break;
    case SB_RIGHT:
        position = maximum;
        break;
    default:
        return;
    }

    position = std::clamp(position, info.nMin, maximum);
    if (position != info.nPos) {
        info.fMask = SIF_POS;
        info.nPos = position;
        SetScrollInfo(panel, bar, &info, TRUE);
        InvalidateRect(panel, nullptr, TRUE);
    }
}

LRESULT CALLBACK treePanelProcedure(HWND panel, UINT message,
                                    WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_SIZE:
        updateTreeScrollbars(panel);
        return 0;
    case WM_HSCROLL:
        scrollTreePanel(panel, SB_HORZ, LOWORD(wParam), HIWORD(wParam));
        return 0;
    case WM_VSCROLL:
        scrollTreePanel(panel, SB_VERT, LOWORD(wParam), HIWORD(wParam));
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(panel, &paint);
        if (g_treeRoot) {
            SCROLLINFO horizontal{};
            horizontal.cbSize = sizeof(horizontal);
            horizontal.fMask = SIF_POS;
            GetScrollInfo(panel, SB_HORZ, &horizontal);
            SCROLLINFO vertical{};
            vertical.cbSize = sizeof(vertical);
            vertical.fMask = SIF_POS;
            GetScrollInfo(panel, SB_VERT, &vertical);
            drawTree(dc, g_treeRoot, -horizontal.nPos, -vertical.nPos);
        }
        EndPaint(panel, &paint);
        return 0;
    }
    default:
        return DefWindowProcA(panel, message, wParam, lParam);
    }
}

HWND createControl(HWND parent, const char* className, const char* text,
                   DWORD style, int controlId) {
    HWND control = CreateWindowExA(
        0, className, text, WS_CHILD | WS_VISIBLE | style,
        0, 0, 0, 0, parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(controlId)),
        GetModuleHandleA(nullptr), nullptr);
    if (control && g_font) {
        SendMessageA(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
    }
    return control;
}

bool createControls(HWND window) {
    g_font = reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

    g_controls.sourceMode = createControl(
        window, "BUTTON", "Source program",
        BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, kSourceModeId);
    g_controls.tokenListMode = createControl(
        window, "BUTTON", "Token list",
        BS_AUTORADIOBUTTON | WS_TABSTOP, kTokenListModeId);
    g_controls.loadFile = createControl(
        window, "BUTTON", "Load file...",
        BS_PUSHBUTTON | WS_TABSTOP, kLoadFileId);
    g_controls.inputEdit = createControl(
        window, "EDIT", "",
        WS_BORDER | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL |
            ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL,
        kInputEditId);
    g_controls.parse = createControl(
        window, "BUTTON", "Parse",
        BS_PUSHBUTTON | WS_TABSTOP, kParseId);
    g_controls.verdict = createControl(
        window, "STATIC", "Verdict: Not parsed",
        SS_LEFT, kVerdictId);
    g_controls.invalidInput = createControl(
        window, "STATIC", "Invalid input: -",
        SS_LEFT, kInvalidInputId);
    g_controls.syntaxError = createControl(
        window, "STATIC", "Syntax error: -",
        SS_LEFT, kSyntaxErrorId);
    g_controls.fileStatus = createControl(
        window, "STATIC", "File: (none)",
        SS_LEFT, kFileStatusId);
    g_controls.fileError = createControl(
        window, "STATIC", "File error: -",
        SS_LEFT, kFileErrorId);
    g_controls.treePanel = CreateWindowExA(
        WS_EX_CLIENTEDGE, kTreePanelClass, "",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_HSCROLL | WS_VSCROLL,
        0, 0, 0, 0, window,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(kTreePanelId)),
        GetModuleHandleA(nullptr), nullptr);
    if (g_controls.treePanel && g_font) {
        SendMessageA(g_controls.treePanel, WM_SETFONT,
                     reinterpret_cast<WPARAM>(g_font), TRUE);
    }

    if (!g_controls.sourceMode || !g_controls.tokenListMode ||
        !g_controls.loadFile || !g_controls.inputEdit || !g_controls.parse ||
        !g_controls.verdict || !g_controls.invalidInput ||
        !g_controls.syntaxError || !g_controls.fileStatus ||
        !g_controls.fileError || !g_controls.treePanel) {
        return false;
    }

    SendMessageA(g_controls.sourceMode, BM_SETCHECK, BST_CHECKED, 0);
    return true;
}

void layoutControls(HWND window) {
    RECT client{};
    GetClientRect(window, &client);

    constexpr int margin = 16;
    constexpr int modeTop = 16;
    constexpr int controlHeight = 28;
    constexpr int detailsHeight = 22;
    constexpr int bottomAreaHeight = 132;
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    const int contentWidth = width - 2 * margin;
    const int loadWidth = 120;
    const int parseWidth = 100;
    const int inputTop = 86;
    const int availableContentHeight =
        std::max(180, height - inputTop - bottomAreaHeight - 8);
    const int inputHeight = availableContentHeight / 2;
    const int treeTop = inputTop + inputHeight + 8;
    const int treeHeight = std::max(48, height - bottomAreaHeight - treeTop);

    MoveWindow(g_controls.sourceMode, margin, modeTop, 150, controlHeight, TRUE);
    MoveWindow(g_controls.tokenListMode, margin + 160, modeTop, 110,
               controlHeight, TRUE);
    MoveWindow(g_controls.loadFile, width - margin - loadWidth, modeTop,
               loadWidth, controlHeight, TRUE);
    MoveWindow(g_controls.fileStatus, margin, 52, contentWidth, detailsHeight,
               TRUE);
    MoveWindow(g_controls.inputEdit, margin, inputTop, contentWidth,
               inputHeight, TRUE);
    MoveWindow(g_controls.treePanel, margin, treeTop, contentWidth,
               treeHeight, TRUE);
    MoveWindow(g_controls.parse, margin, height - 118, parseWidth,
               controlHeight, TRUE);
    MoveWindow(g_controls.verdict, margin + parseWidth + 18, height - 118,
               contentWidth - parseWidth - 18, detailsHeight, TRUE);
    MoveWindow(g_controls.invalidInput, margin, height - 84, contentWidth,
               detailsHeight, TRUE);
    MoveWindow(g_controls.syntaxError, margin, height - 54, contentWidth,
               detailsHeight, TRUE);
    MoveWindow(g_controls.fileError, margin, height - 24, contentWidth,
               detailsHeight, TRUE);
}

std::string normalizeLineBreaks(const std::string& text) {
    std::string normalized;
    normalized.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            normalized += "\r\n";
            if (i + 1 < text.size() && text[i + 1] == '\n') {
                ++i;
            }
        } else if (text[i] == '\n') {
            normalized += "\r\n";
        } else {
            normalized += text[i];
        }
    }
    return normalized;
}

void setFileError(const char* message) {
    std::string text = "File error: ";
    text += message;
    SetWindowTextA(g_controls.fileError, text.c_str());
}

void loadFile(HWND window) {
    char fileName[32768] = {};
    static const char filter[] =
        "Text files (*.txt)\0*.txt\0All files (*.*)\0*.*\0\0";

    OPENFILENAMEA dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = window;
    dialog.lpstrFilter = filter;
    dialog.nFilterIndex = 1;
    dialog.lpstrFile = fileName;
    dialog.nMaxFile = sizeof(fileName);
    dialog.lpstrDefExt = "txt";
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER;

    if (!GetOpenFileNameA(&dialog)) {
        if (CommDlgExtendedError() != 0) {
            setFileError("The file dialog could not be opened.");
        }
        return;
    }

    std::ifstream input(fileName, std::ios::binary);
    if (!input) {
        setFileError("Could not open the selected file.");
        return;
    }

    std::string contents((std::istreambuf_iterator<char>(input)),
                         std::istreambuf_iterator<char>());
    if (input.bad()) {
        setFileError("Could not read the selected file.");
        return;
    }

    const std::string normalized = normalizeLineBreaks(contents);
    if (!SetWindowTextA(g_controls.inputEdit, normalized.c_str())) {
        setFileError("Could not display the selected file.");
        return;
    }

    std::string status = "File: ";
    status += fileName;
    SetWindowTextA(g_controls.fileStatus, status.c_str());
    SetWindowTextA(g_controls.fileError, "File error: -");
}

std::string getInputText() {
    const int length = GetWindowTextLengthA(g_controls.inputEdit);
    std::vector<char> buffer(static_cast<size_t>(length) + 1, '\0');
    GetWindowTextA(g_controls.inputEdit, buffer.data(),
                   static_cast<int>(buffer.size()));
    return std::string(buffer.data());
}

void setInvalidInput(const std::string& details) {
    SetWindowTextA(g_controls.invalidInput,
                   ("Invalid input: " + details).c_str());
}

void runPipeline() {
    if (g_treeRoot) {
        freeTree(g_treeRoot);
        g_treeRoot = nullptr;
    }
    updateTreeScrollbars(g_controls.treePanel);
    InvalidateRect(g_controls.treePanel, nullptr, TRUE);
    SetWindowTextA(g_controls.verdict, "Verdict: Not accepted");
    SetWindowTextA(g_controls.invalidInput, "Invalid input: -");
    SetWindowTextA(g_controls.syntaxError, "Syntax error: -");

    const std::string input = getInputText();
    std::vector<Token> tokens;
    if (g_inputMode == InputMode::SourceProgram) {
        ScanResult scanResult = scanSource(input);
        if (!scanResult.warnings.empty()) {
            std::string warnings;
            for (const ScanWarning& warning : scanResult.warnings) {
                if (!warnings.empty()) {
                    warnings += " | ";
                }
                warnings += "Line " + std::to_string(warning.line) +
                            ": " + warning.text;
            }
            setInvalidInput(warnings);
            return;
        }
        tokens = std::move(scanResult.tokens);
    } else {
        TokenReadResult tokenResult = readTokenList(input);
        if (!tokenResult.errors.empty()) {
            std::string errors;
            for (const std::string& error : tokenResult.errors) {
                if (!errors.empty()) {
                    errors += " | ";
                }
                errors += error;
            }
            setInvalidInput(errors);
            return;
        }
        tokens = std::move(tokenResult.tokens);
    }

    ParseResult parseResult = parseTokens(tokens);
    if (!parseResult.ok) {
        SetWindowTextA(g_controls.syntaxError,
                       ("Syntax error: " + parseResult.error).c_str());
        freeTree(parseResult.root);
        return;
    }

    g_treeRoot = parseResult.root;
    layoutTree(g_treeRoot);
    updateTreeScrollbars(g_controls.treePanel);
    InvalidateRect(g_controls.treePanel, nullptr, TRUE);
    SetWindowTextA(g_controls.verdict, "Verdict: Accepted");
}

LRESULT CALLBACK windowProcedure(HWND window, UINT message,
                                 WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        if (!createControls(window)) {
            return -1;
        }
        layoutControls(window);
        return 0;
    case WM_SIZE:
        layoutControls(window);
        return 0;
    case WM_COMMAND:
        if (HIWORD(wParam) == BN_CLICKED) {
            switch (LOWORD(wParam)) {
            case kSourceModeId:
                g_inputMode = InputMode::SourceProgram;
                return 0;
            case kTokenListModeId:
                g_inputMode = InputMode::TokenList;
                return 0;
            case kLoadFileId:
                loadFile(window);
                return 0;
            case kParseId:
                runPipeline();
                return 0;
            default:
                break;
            }
        }
        return 0;
    case WM_GETMINMAXINFO: {
        auto* limits = reinterpret_cast<MINMAXINFO*>(lParam);
        limits->ptMinTrackSize.x = 640;
        limits->ptMinTrackSize.y = 460;
        return 0;
    }
    case WM_DESTROY:
        if (g_treeRoot) {
            freeTree(g_treeRoot);
            g_treeRoot = nullptr;
        }
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(window, message, wParam, lParam);
    }
}

} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int showCommand) {
    WNDCLASSEXA treePanelClass{};
    treePanelClass.cbSize = sizeof(treePanelClass);
    treePanelClass.lpfnWndProc = treePanelProcedure;
    treePanelClass.hInstance = instance;
    treePanelClass.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    treePanelClass.hbrBackground =
        reinterpret_cast<HBRUSH>(static_cast<INT_PTR>(COLOR_WINDOW + 1));
    treePanelClass.lpszClassName = kTreePanelClass;
    if (!RegisterClassExA(&treePanelClass)) {
        return 1;
    }

    WNDCLASSEXA windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = windowProcedure;
    windowClass.hInstance = instance;
    windowClass.hIcon = LoadIconA(nullptr, IDI_APPLICATION);
    windowClass.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    windowClass.hbrBackground =
        reinterpret_cast<HBRUSH>(static_cast<INT_PTR>(COLOR_WINDOW + 1));
    windowClass.lpszClassName = kWindowClass;

    if (!RegisterClassExA(&windowClass)) {
        return 1;
    }

    HWND window = CreateWindowExA(
        0, kWindowClass, kWindowTitle, WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1040, 720,
        nullptr, nullptr, instance, nullptr);
    if (!window) {
        return 1;
    }

    ShowWindow(window, showCommand);
    UpdateWindow(window);

    MSG message{};
    while (GetMessageA(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return static_cast<int>(message.wParam);
}
