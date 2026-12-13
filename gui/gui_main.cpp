#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
// Win32 headers use names that collide with the frozen project enums.
#define TokenType Win32TokenType
#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <windowsx.h>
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
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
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
    kFitTreeId,
    kInputEditId,
    kParseId,
    kStatusId,
    kFilePathId,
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
    HWND fitTree = nullptr;
    HWND inputEdit = nullptr;
    HWND parse = nullptr;
    HWND status = nullptr;
    HWND filePath = nullptr;
    HWND treePanel = nullptr;
};

enum class StatusKind {
    Neutral,
    Accepted,
    Error
};

Controls g_controls;
HFONT g_font = nullptr;
HFONT g_inputFont = nullptr;
UINT g_dpi = 96;
UINT g_systemDpi = 96;
InputMode g_inputMode = InputMode::SourceProgram;
StatusKind g_statusKind = StatusKind::Neutral;
TreeNode* g_treeRoot = nullptr;
float g_treeScale = 1.0f;
int g_treeScrollX = 0;
int g_treeScrollY = 0;
bool g_treePanning = false;
POINT g_panStart{};
int g_panStartX = 0;
int g_panStartY = 0;

int dpiScale(int value) {
    return MulDiv(value, static_cast<int>(g_dpi), 96);
}

int scaledTreeExtent(int extent) {
    return static_cast<int>(std::ceil(extent * g_treeScale));
}

void updateTreeScrollbars(HWND panel) {
    if (!panel) return;
    RECT client{};
    GetClientRect(panel, &client);
    int treeWidth = 0;
    int treeHeight = 0;
    if (g_treeRoot) getTreeSize(g_treeRoot, treeWidth, treeHeight);

    const int scaledWidth = scaledTreeExtent(treeWidth);
    const int scaledHeight = scaledTreeExtent(treeHeight);
    const int clientWidth = static_cast<int>(client.right - client.left);
    const int clientHeight = static_cast<int>(client.bottom - client.top);
    g_treeScrollX = std::clamp(g_treeScrollX, 0,
                               std::max(0, scaledWidth - clientWidth));
    g_treeScrollY = std::clamp(g_treeScrollY, 0,
                               std::max(0, scaledHeight - clientHeight));

    SCROLLINFO horizontal{};
    horizontal.cbSize = sizeof(horizontal);
    horizontal.fMask = SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL;
    horizontal.nMin = 0;
    horizontal.nMax = std::max(0, scaledWidth - 1);
    horizontal.nPage = static_cast<UINT>(clientWidth);
    horizontal.nPos = g_treeScrollX;
    SetScrollInfo(panel, SB_HORZ, &horizontal, TRUE);

    SCROLLINFO vertical{};
    vertical.cbSize = sizeof(vertical);
    vertical.fMask = SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL;
    vertical.nMin = 0;
    vertical.nMax = std::max(0, scaledHeight - 1);
    vertical.nPage = static_cast<UINT>(clientHeight);
    vertical.nPos = g_treeScrollY;
    SetScrollInfo(panel, SB_VERT, &vertical, TRUE);

    horizontal.fMask = SIF_POS;
    vertical.fMask = SIF_POS;
    GetScrollInfo(panel, SB_HORZ, &horizontal);
    GetScrollInfo(panel, SB_VERT, &vertical);
    g_treeScrollX = horizontal.nPos;
    g_treeScrollY = vertical.nPos;
}

void scrollTreeTo(HWND panel, int x, int y) {
    g_treeScrollX = x;
    g_treeScrollY = y;
    updateTreeScrollbars(panel);
    InvalidateRect(panel, nullptr, TRUE);
}

void scrollTreePanel(HWND panel, int bar, int command) {
    SCROLLINFO info{};
    info.cbSize = sizeof(info);
    info.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    GetScrollInfo(panel, bar, &info);

    int position = info.nPos;
    const int maximum =
        std::max(info.nMin, info.nMax - static_cast<int>(info.nPage) + 1);
    switch (command) {
    case SB_LINELEFT: --position; break;
    case SB_LINERIGHT: ++position; break;
    case SB_PAGELEFT: position -= static_cast<int>(info.nPage); break;
    case SB_PAGERIGHT: position += static_cast<int>(info.nPage); break;
    case SB_THUMBPOSITION:
    case SB_THUMBTRACK:
        info.fMask = SIF_TRACKPOS;
        GetScrollInfo(panel, bar, &info);
        position = info.nTrackPos;
        break;
    case SB_LEFT: position = info.nMin; break;
    case SB_RIGHT: position = maximum; break;
    default: return;
    }

    position = std::clamp(position, info.nMin, maximum);
    if (bar == SB_HORZ) scrollTreeTo(panel, position, g_treeScrollY);
    else scrollTreeTo(panel, g_treeScrollX, position);
}

void fitTreeToPanel(HWND panel) {
    RECT client{};
    GetClientRect(panel, &client);
    int treeWidth = 0;
    int treeHeight = 0;
    if (g_treeRoot) getTreeSize(g_treeRoot, treeWidth, treeHeight);

    if (treeWidth > 0 && treeHeight > 0 &&
        client.right > 0 && client.bottom > 0) {
        const float widthScale =
            static_cast<float>(client.right) / static_cast<float>(treeWidth);
        const float heightScale =
            static_cast<float>(client.bottom) / static_cast<float>(treeHeight);
        g_treeScale = std::min({widthScale, heightScale, 1.0f});
    } else {
        g_treeScale = 1.0f;
    }
    g_treeScrollX = 0;
    g_treeScrollY = 0;
    updateTreeScrollbars(panel);
    InvalidateRect(panel, nullptr, TRUE);
}

void zoomTreeAt(HWND panel, float factor, const POINT& anchor) {
    RECT client{};
    GetClientRect(panel, &client);
    int treeWidth = 0;
    int treeHeight = 0;
    if (g_treeRoot) getTreeSize(g_treeRoot, treeWidth, treeHeight);
    const int oldWidth = scaledTreeExtent(treeWidth);
    const int oldHeight = scaledTreeExtent(treeHeight);
    const int oldBaseX = std::max(
        0, (static_cast<int>(client.right) - oldWidth) / 2);
    const int oldBaseY = std::max(
        0, (static_cast<int>(client.bottom) - oldHeight) / 2);
    const float worldX =
        static_cast<float>(anchor.x - oldBaseX + g_treeScrollX) / g_treeScale;
    const float worldY =
        static_cast<float>(anchor.y - oldBaseY + g_treeScrollY) / g_treeScale;

    g_treeScale = std::clamp(g_treeScale * factor, 0.25f, 3.0f);
    const int newWidth = scaledTreeExtent(treeWidth);
    const int newHeight = scaledTreeExtent(treeHeight);
    const int newBaseX = std::max(
        0, (static_cast<int>(client.right) - newWidth) / 2);
    const int newBaseY = std::max(
        0, (static_cast<int>(client.bottom) - newHeight) / 2);
    g_treeScrollX = static_cast<int>(
        std::lround(worldX * g_treeScale - (anchor.x - newBaseX)));
    g_treeScrollY = static_cast<int>(
        std::lround(worldY * g_treeScale - (anchor.y - newBaseY)));
    updateTreeScrollbars(panel);
    InvalidateRect(panel, nullptr, TRUE);
}

void handleTreeKey(HWND panel, WPARAM key) {
    RECT client{};
    GetClientRect(panel, &client);
    const int step = dpiScale(40);
    const int pageY = std::max(
        1, static_cast<int>(client.bottom - client.top));
    switch (key) {
    case VK_LEFT: scrollTreeTo(panel, g_treeScrollX - step, g_treeScrollY); break;
    case VK_RIGHT: scrollTreeTo(panel, g_treeScrollX + step, g_treeScrollY); break;
    case VK_UP: scrollTreeTo(panel, g_treeScrollX, g_treeScrollY - step); break;
    case VK_DOWN: scrollTreeTo(panel, g_treeScrollX, g_treeScrollY + step); break;
    case VK_PRIOR: scrollTreeTo(panel, g_treeScrollX, g_treeScrollY - pageY); break;
    case VK_NEXT: scrollTreeTo(panel, g_treeScrollX, g_treeScrollY + pageY); break;
    case VK_HOME: scrollTreeTo(panel, 0, 0); break;
    case VK_END:
        scrollTreeTo(panel, std::numeric_limits<int>::max(),
                     std::numeric_limits<int>::max());
        break;
    default: break;
    }
}

void applyFonts() {
    const HWND controls[] = {
        g_controls.sourceMode, g_controls.tokenListMode, g_controls.loadFile,
        g_controls.fitTree, g_controls.parse, g_controls.status,
        g_controls.filePath, g_controls.treePanel
    };
    for (HWND control : controls) {
        if (control) {
            SendMessageA(control, WM_SETFONT,
                         reinterpret_cast<WPARAM>(g_font), TRUE);
        }
    }
    if (g_controls.inputEdit) {
        SendMessageA(g_controls.inputEdit, WM_SETFONT,
                     reinterpret_cast<WPARAM>(g_inputFont), TRUE);
    }
}

bool recreateFonts() {
    NONCLIENTMETRICSA metrics{};
    metrics.cbSize = sizeof(metrics);
    if (!SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof(metrics),
                               &metrics, 0)) {
        return false;
    }

    LOGFONTA uiDescription = metrics.lfMessageFont;
    uiDescription.lfHeight =
        MulDiv(uiDescription.lfHeight, static_cast<int>(g_dpi),
               static_cast<int>(g_systemDpi));
    lstrcpynA(uiDescription.lfFaceName, "Segoe UI", LF_FACESIZE);
    LOGFONTA inputDescription = uiDescription;
    lstrcpynA(inputDescription.lfFaceName, "Consolas", LF_FACESIZE);
    HFONT newUiFont = CreateFontIndirectA(&uiDescription);
    HFONT newInputFont = CreateFontIndirectA(&inputDescription);
    if (!newUiFont || !newInputFont) {
        if (newUiFont) DeleteObject(newUiFont);
        if (newInputFont) DeleteObject(newInputFont);
        return false;
    }

    HFONT oldUiFont = g_font;
    HFONT oldInputFont = g_inputFont;
    g_font = newUiFont;
    g_inputFont = newInputFont;
    applyFonts();
    if (oldUiFont) DeleteObject(oldUiFont);
    if (oldInputFont) DeleteObject(oldInputFont);
    return true;
}

void releaseFonts() {
    const HFONT stockFont =
        reinterpret_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    const HWND controls[] = {
        g_controls.sourceMode, g_controls.tokenListMode, g_controls.loadFile,
        g_controls.fitTree, g_controls.parse, g_controls.status,
        g_controls.filePath, g_controls.treePanel
    };
    for (HWND control : controls) {
        if (control) {
            SendMessageA(control, WM_SETFONT,
                         reinterpret_cast<WPARAM>(stockFont), TRUE);
        }
    }
    if (g_controls.inputEdit) {
        SendMessageA(g_controls.inputEdit, WM_SETFONT,
                     reinterpret_cast<WPARAM>(stockFont), TRUE);
    }
    if (g_font) DeleteObject(g_font);
    if (g_inputFont) DeleteObject(g_inputFont);
    g_font = nullptr;
    g_inputFont = nullptr;
}

LRESULT CALLBACK treePanelProcedure(HWND panel, UINT message,
                                    WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_SIZE:
        updateTreeScrollbars(panel);
        return 0;
    case WM_HSCROLL:
        scrollTreePanel(panel, SB_HORZ, LOWORD(wParam));
        return 0;
    case WM_VSCROLL:
        scrollTreePanel(panel, SB_VERT, LOWORD(wParam));
        return 0;
    case WM_MOUSEWHEEL: {
        const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        POINT cursor{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ScreenToClient(panel, &cursor);
        const WPARAM keys = GET_KEYSTATE_WPARAM(wParam);
        if ((keys & MK_CONTROL) != 0) {
            zoomTreeAt(panel,
                       std::pow(1.15f, static_cast<float>(delta) / WHEEL_DELTA),
                       cursor);
        } else {
                    const int amount = (delta / WHEEL_DELTA) * dpiScale(60);
            if ((keys & MK_SHIFT) != 0)
                scrollTreeTo(panel, g_treeScrollX - amount, g_treeScrollY);
            else
                scrollTreeTo(panel, g_treeScrollX, g_treeScrollY - amount);
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
        SetFocus(panel);
        g_treePanning = true;
        g_panStart = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        g_panStartX = g_treeScrollX;
        g_panStartY = g_treeScrollY;
        SetCapture(panel);
        SetCursor(LoadCursorA(nullptr, IDC_HAND));
        return 0;
    case WM_MOUSEMOVE:
        if (g_treePanning) {
            const int x = GET_X_LPARAM(lParam);
            const int y = GET_Y_LPARAM(lParam);
            scrollTreeTo(panel, g_panStartX - (x - g_panStart.x),
                         g_panStartY - (y - g_panStart.y));
            SetCursor(LoadCursorA(nullptr, IDC_HAND));
        }
        return 0;
    case WM_LBUTTONUP:
        if (g_treePanning) {
            g_treePanning = false;
            ReleaseCapture();
            SetCursor(LoadCursorA(nullptr, IDC_ARROW));
        }
        return 0;
    case WM_CAPTURECHANGED:
        g_treePanning = false;
        return 0;
    case WM_SETCURSOR:
        if (g_treePanning) {
            SetCursor(LoadCursorA(nullptr, IDC_HAND));
            return TRUE;
        }
        return DefWindowProcA(panel, message, wParam, lParam);
    case WM_LBUTTONDBLCLK:
        SetFocus(panel);
        fitTreeToPanel(panel);
        return 0;
    case WM_KEYDOWN:
        handleTreeKey(panel, wParam);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC windowDc = BeginPaint(panel, &paint);
        RECT client{};
        GetClientRect(panel, &client);
        const int width = static_cast<int>(client.right - client.left);
        const int height = static_cast<int>(client.bottom - client.top);
        HDC memoryDc = CreateCompatibleDC(windowDc);
        HBITMAP bitmap = memoryDc
            ? CreateCompatibleBitmap(windowDc, width, height)
            : nullptr;
        HGDIOBJ oldBitmap = bitmap ? SelectObject(memoryDc, bitmap) : nullptr;
        const bool buffered = bitmap && oldBitmap && oldBitmap != HGDI_ERROR;
        HDC drawDc = buffered ? memoryDc : windowDc;
        FillRect(drawDc, &client, GetSysColorBrush(COLOR_WINDOW));
        if (g_treeRoot) {
            int treeWidth = 0;
            int treeHeight = 0;
            getTreeSize(g_treeRoot, treeWidth, treeHeight);
            const int scaledWidth = scaledTreeExtent(treeWidth);
            const int scaledHeight = scaledTreeExtent(treeHeight);
            const int baseX = std::max(0, (width - scaledWidth) / 2);
            const int baseY = std::max(0, (height - scaledHeight) / 2);
            drawTree(drawDc, g_treeRoot, baseX - g_treeScrollX,
                     baseY - g_treeScrollY, g_treeScale);
        }
        if (buffered) {
            BitBlt(windowDc, 0, 0, width, height, memoryDc, 0, 0, SRCCOPY);
            SelectObject(memoryDc, oldBitmap);
        }
        if (bitmap) DeleteObject(bitmap);
        if (memoryDc) DeleteDC(memoryDc);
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
    if (!recreateFonts()) return false;

    g_controls.sourceMode = createControl(
        window, "BUTTON", "Source program",
        BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, kSourceModeId);
    g_controls.tokenListMode = createControl(
        window, "BUTTON", "Token list",
        BS_AUTORADIOBUTTON | WS_TABSTOP, kTokenListModeId);
    g_controls.loadFile = createControl(
        window, "BUTTON", "Load file...",
        BS_PUSHBUTTON | WS_TABSTOP, kLoadFileId);
    g_controls.fitTree = createControl(
        window, "BUTTON", "Fit tree",
        BS_PUSHBUTTON | WS_TABSTOP, kFitTreeId);
    g_controls.inputEdit = createControl(
        window, "EDIT", "",
        WS_BORDER | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL |
            ES_AUTOHSCROLL | WS_VSCROLL,
        kInputEditId);
    g_controls.parse = createControl(
        window, "BUTTON", "Parse",
        BS_PUSHBUTTON | WS_TABSTOP, kParseId);
    g_controls.status = createControl(
        window, "STATIC", "Ready",
        SS_LEFT, kStatusId);
    g_controls.filePath = createControl(
        window, "STATIC", "File: (none)",
        SS_LEFT | SS_PATHELLIPSIS, kFilePathId);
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
    if (g_controls.inputEdit && g_inputFont) {
        SendMessageA(g_controls.inputEdit, WM_SETFONT,
                     reinterpret_cast<WPARAM>(g_inputFont), TRUE);
    }

    if (!g_controls.sourceMode || !g_controls.tokenListMode ||
        !g_controls.loadFile || !g_controls.fitTree || !g_controls.inputEdit ||
        !g_controls.parse || !g_controls.status || !g_controls.filePath ||
        !g_controls.treePanel) {
        return false;
    }

    SendMessageA(g_controls.sourceMode, BM_SETCHECK, BST_CHECKED, 0);
    return true;
}

void layoutControls(HWND window) {
    RECT client{};
    GetClientRect(window, &client);

    const int margin = dpiScale(16);
    const int modeTop = dpiScale(16);
    const int controlHeight = dpiScale(28);
    const int detailsHeight = dpiScale(22);
    const int bottomAreaHeight = dpiScale(42);
    const int width = static_cast<int>(client.right - client.left);
    const int height = static_cast<int>(client.bottom - client.top);
    const int contentWidth = width - 2 * margin;
    const int loadWidth = dpiScale(112);
    const int parseWidth = dpiScale(78);
    const int fitWidth = dpiScale(82);
    const int buttonGap = dpiScale(8);
    const int fitX = width - margin - fitWidth;
    const int parseX = fitX - buttonGap - parseWidth;
    const int loadX = parseX - buttonGap - loadWidth;
    const int inputTop = dpiScale(82);
    const int availableContentHeight =
        std::max(dpiScale(100),
                 height - inputTop - bottomAreaHeight - dpiScale(8));
    const int inputHeight =
        std::max(dpiScale(90), availableContentHeight * 28 / 100);
    const int treeTop = inputTop + inputHeight + dpiScale(8);
    const int treeHeight =
        std::max(dpiScale(48), height - bottomAreaHeight - treeTop);

    MoveWindow(g_controls.sourceMode, margin, modeTop, dpiScale(150),
               controlHeight, TRUE);
    MoveWindow(g_controls.tokenListMode, margin + dpiScale(160), modeTop,
               dpiScale(110),
               controlHeight, TRUE);
    MoveWindow(g_controls.loadFile, loadX, modeTop, loadWidth, controlHeight,
               TRUE);
    MoveWindow(g_controls.parse, parseX, modeTop, parseWidth, controlHeight,
               TRUE);
    MoveWindow(g_controls.fitTree, fitX, modeTop, fitWidth, controlHeight,
               TRUE);
    MoveWindow(g_controls.filePath, margin, dpiScale(52), contentWidth,
               detailsHeight, TRUE);
    MoveWindow(g_controls.inputEdit, margin, inputTop, contentWidth,
               inputHeight, TRUE);
    MoveWindow(g_controls.treePanel, margin, treeTop, contentWidth,
               treeHeight, TRUE);
    MoveWindow(g_controls.status, margin, height - detailsHeight - dpiScale(8),
               contentWidth, detailsHeight, TRUE);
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
    SetWindowTextA(g_controls.status, (std::string("File error: ") + message).c_str());
    g_statusKind = StatusKind::Error;
    InvalidateRect(g_controls.status, nullptr, TRUE);
}

void setStatus(const std::string& message, StatusKind kind) {
    SetWindowTextA(g_controls.status, message.c_str());
    g_statusKind = kind;
    InvalidateRect(g_controls.status, nullptr, TRUE);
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
    SetWindowTextA(g_controls.filePath, status.c_str());
    setStatus("File loaded. Ready to parse.", StatusKind::Neutral);
}

std::string getInputText() {
    const int length = GetWindowTextLengthA(g_controls.inputEdit);
    std::vector<char> buffer(static_cast<size_t>(length) + 1, '\0');
    GetWindowTextA(g_controls.inputEdit, buffer.data(),
                   static_cast<int>(buffer.size()));
    return std::string(buffer.data());
}

void setInvalidInput(const std::string& details) {
    setStatus("Invalid input: " + details, StatusKind::Error);
}

void runPipeline() {
    if (g_treeRoot) {
        freeTree(g_treeRoot);
        g_treeRoot = nullptr;
    }
    updateTreeScrollbars(g_controls.treePanel);
    InvalidateRect(g_controls.treePanel, nullptr, TRUE);
    setStatus("Parsing...", StatusKind::Neutral);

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
        setStatus("Syntax error: " + parseResult.error, StatusKind::Error);
        freeTree(parseResult.root);
        return;
    }

    g_treeRoot = parseResult.root;
    layoutTree(g_treeRoot);
    fitTreeToPanel(g_controls.treePanel);
    setStatus("Accepted", StatusKind::Accepted);
}

void selectInputMode(InputMode mode) {
    if (g_inputMode == mode) return;
    g_inputMode = mode;
    if (g_treeRoot) {
        freeTree(g_treeRoot);
        g_treeRoot = nullptr;
    }
    g_treeScale = 1.0f;
    g_treeScrollX = 0;
    g_treeScrollY = 0;
    updateTreeScrollbars(g_controls.treePanel);
    InvalidateRect(g_controls.treePanel, nullptr, TRUE);
    setStatus("Input mode changed. Ready to parse.", StatusKind::Neutral);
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
    case WM_DPICHANGED: {
        g_dpi = HIWORD(wParam);
        recreateFonts();
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(window, nullptr, suggested->left, suggested->top,
                     suggested->right - suggested->left,
                     suggested->bottom - suggested->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        layoutControls(window);
        updateTreeScrollbars(g_controls.treePanel);
        InvalidateRect(g_controls.treePanel, nullptr, TRUE);
        return 0;
    }
    case WM_COMMAND:
        if (HIWORD(wParam) != BN_CLICKED) {
            return DefWindowProcA(window, message, wParam, lParam);
        }
        switch (LOWORD(wParam)) {
        case kSourceModeId:
            selectInputMode(InputMode::SourceProgram);
            return 0;
        case kTokenListModeId:
            selectInputMode(InputMode::TokenList);
            return 0;
        case kLoadFileId:
            loadFile(window);
            return 0;
        case kFitTreeId:
            fitTreeToPanel(g_controls.treePanel);
            return 0;
        case kParseId:
            runPipeline();
            return 0;
        default:
            return DefWindowProcA(window, message, wParam, lParam);
        }
    case WM_CTLCOLORSTATIC: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        HWND control = reinterpret_cast<HWND>(lParam);
        SetBkMode(dc, TRANSPARENT);
        if (control == g_controls.status) {
            const COLORREF color = g_statusKind == StatusKind::Accepted
                ? RGB(0, 128, 0)
                : (g_statusKind == StatusKind::Error
                    ? RGB(190, 0, 0)
                    : GetSysColor(COLOR_BTNTEXT));
            SetTextColor(dc, color);
        }
        return reinterpret_cast<INT_PTR>(GetSysColorBrush(COLOR_3DFACE));
    }
    case WM_GETMINMAXINFO: {
        auto* limits = reinterpret_cast<MINMAXINFO*>(lParam);
        limits->ptMinTrackSize.x = dpiScale(640);
        limits->ptMinTrackSize.y = dpiScale(460);
        return 0;
    }
    case WM_DESTROY:
        if (g_treeRoot) {
            freeTree(g_treeRoot);
            g_treeRoot = nullptr;
        }
        releaseFonts();
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(window, message, wParam, lParam);
    }
}

} // namespace

namespace {

void enablePerMonitorDpiAwareness() {
    using SetDpiAwarenessContextFunction = BOOL(WINAPI*)(HANDLE);
    HMODULE user32 = GetModuleHandleA("user32.dll");
    FARPROC procedure = user32
        ? GetProcAddress(user32, "SetProcessDpiAwarenessContext")
        : nullptr;
    SetDpiAwarenessContextFunction setDpiAwarenessContext = nullptr;
    static_assert(sizeof(setDpiAwarenessContext) == sizeof(procedure));
    std::memcpy(&setDpiAwarenessContext, &procedure, sizeof(procedure));
    const HANDLE perMonitorV2 =
        reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4));
    if (!setDpiAwarenessContext || !setDpiAwarenessContext(perMonitorV2)) {
        SetProcessDPIAware();
    }
}

UINT querySystemDpi() {
    HDC dc = GetDC(nullptr);
    if (!dc) return 96;
    const int dpi = GetDeviceCaps(dc, LOGPIXELSX);
    ReleaseDC(nullptr, dc);
    return dpi > 0 ? static_cast<UINT>(dpi) : 96;
}

} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int showCommand) {
    enablePerMonitorDpiAwareness();
    g_systemDpi = querySystemDpi();
    g_dpi = g_systemDpi;

    INITCOMMONCONTROLSEX commonControls{};
    commonControls.dwSize = sizeof(commonControls);
    commonControls.dwICC = ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    if (!InitCommonControlsEx(&commonControls)) {
        return 1;
    }

    WNDCLASSEXA treePanelClass{};
    treePanelClass.cbSize = sizeof(treePanelClass);
    treePanelClass.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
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
        reinterpret_cast<HBRUSH>(static_cast<INT_PTR>(COLOR_3DFACE + 1));
    windowClass.lpszClassName = kWindowClass;

    if (!RegisterClassExA(&windowClass)) {
        return 1;
    }

    HWND window = CreateWindowExA(
        0, kWindowClass, kWindowTitle, WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, dpiScale(1040), dpiScale(720),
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
