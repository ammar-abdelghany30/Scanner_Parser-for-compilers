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
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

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
