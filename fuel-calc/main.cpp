//油耗计算程序 - 无中文字符串版本
#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")

// 控件ID
#define ID_BTN_IMPORT 1001
#define ID_EDIT_PATH  1003
#define ID_LIST_DATA  1004
#define ID_STATIC_RESULT 1005
#define ID_BTN_OPEN_FOLDER 1006
// 将数据类型与逻辑拆到单独文件
#include "fuel.h"

// 全局变量（在此定义，fuel.h 中为 extern 声明）
HWND g_hWnd, g_hEditPath, g_hListData, g_hStaticResult, g_hBtnOpenFolder;
static HWND g_hPathLabel, g_hBtnImport;
WCHAR g_szFilePath[MAX_PATH] = { 0 };

std::vector<FuelRecord> g_records;
static double g_listLeftColumnRatio = 0.5;
static int g_dragStartLeftWidth = 0;
static int g_dragStartRightWidth = 0;
static bool g_trackingMiddleDivider = false;

static int GetListColumnAreaWidth(HWND list) {
    RECT client = {};
    if (!list || !GetClientRect(list, &client)) return 0;
    const int clientWidth = static_cast<int>(client.right - client.left);
    return (std::max)(0, clientWidth - 2);
}

static int ClampLeftColumnWidth(int requestedWidth, int totalWidth) {
    const int minimumColumnWidth = 80;
    if (totalWidth < minimumColumnWidth * 2) return totalWidth / 2;
    return (std::max)(minimumColumnWidth,
        (std::min)(requestedWidth, totalWidth - minimumColumnWidth));
}

static void SetListColumnWidths(HWND list, int leftWidth, int totalWidth) {
    if (!list || totalWidth <= 0) return;
    leftWidth = ClampLeftColumnWidth(leftWidth, totalWidth);
    const int rightWidth = totalWidth - leftWidth;
    ListView_SetColumnWidth(list, 0, leftWidth);
    ListView_SetColumnWidth(list, 1, rightWidth);
    g_listLeftColumnRatio = static_cast<double>(leftWidth) / totalWidth;
}

static void FitListColumns(HWND list) {
    const int totalWidth = GetListColumnAreaWidth(list);
    if (totalWidth < 160) return;
    SetListColumnWidths(list, static_cast<int>(totalWidth * g_listLeftColumnRatio), totalWidth);
}

static void TrackListColumnDivider(HWND list, NMHEADER* notification) {
    if (!list || !notification || !notification->pitem || notification->iItem != 0) return;
    const int totalWidth = GetListColumnAreaWidth(list);
    if (totalWidth < 160) return;
    notification->pitem->cxy = ClampLeftColumnWidth(notification->pitem->cxy, totalWidth);
}

static void BeginListColumnResize(HWND list, int column) {
    if (!list || column != 0) {
        g_trackingMiddleDivider = false;
        return;
    }
    g_dragStartLeftWidth = ListView_GetColumnWidth(list, 0);
    g_dragStartRightWidth = ListView_GetColumnWidth(list, 1);
    g_trackingMiddleDivider = true;
}

static void FinishListColumnResize(HWND list) {
    const int totalWidth = GetListColumnAreaWidth(list);
    if (!list || totalWidth < 160) return;

    const int leftWidth = ClampLeftColumnWidth(ListView_GetColumnWidth(list, 0), totalWidth);
    int rightWidth = ListView_GetColumnWidth(list, 1);
    if (g_trackingMiddleDivider) {
        const int delta = leftWidth - g_dragStartLeftWidth;
        rightWidth = g_dragStartRightWidth - (delta * 3) / 2;
    }
    rightWidth = (std::max)(80, (std::min)(rightWidth, totalWidth - leftWidth));
    ListView_SetColumnWidth(list, 0, leftWidth);
    ListView_SetColumnWidth(list, 1, rightWidth);
    g_listLeftColumnRatio = static_cast<double>(leftWidth) / (leftWidth + rightWidth);
    g_trackingMiddleDivider = false;
}

static void LayoutControls(HWND hWnd) {
    RECT client = {};
    if (!GetClientRect(hWnd, &client)) return;

    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) return;

    const int margin = 10;
    const int topY = 10;
    const int topHeight = 25;
    const int buttonGap = 10;
    const int importWidth = 100;
    const int folderWidth = 160;
    const int folderX = width - margin - folderWidth;
    const int importX = folderX - buttonGap - importWidth;
    const int pathX = 120;
    const int pathWidth = (importX - buttonGap) - pathX;

    const int bottomY = height - 40;
    const int listY = 50;
    const int listHeight = (bottomY - 15 > listY) ? bottomY - 15 - listY : 0;
    struct ControlPosition { HWND window; int x; int y; int width; int height; };
    const ControlPosition positions[] = {
        { g_hPathLabel, margin, topY, 100, topHeight },
        { g_hEditPath, pathX, topY, pathWidth, topHeight },
        { g_hBtnImport, importX, topY, importWidth, topHeight },
        { g_hBtnOpenFolder, folderX, topY, folderWidth, topHeight },
        { g_hListData, margin, listY, width - margin * 2, listHeight },
        { g_hStaticResult, margin, bottomY, width - margin * 2, 30 }
    };

    HDWP deferred = BeginDeferWindowPos(static_cast<int>(_countof(positions)));
    bool batchSucceeded = deferred != NULL;
    if (batchSucceeded) {
        for (const ControlPosition& position : positions) {
            if (!position.window) continue;
            deferred = DeferWindowPos(deferred, position.window, NULL, position.x, position.y,
                position.width, position.height, SWP_NOZORDER | SWP_NOACTIVATE);
            if (!deferred) {
                batchSucceeded = false;
                break;
            }
        }
    }
    if (batchSucceeded) {
        EndDeferWindowPos(deferred);
    } else {
        for (const ControlPosition& position : positions) {
            if (position.window) SetWindowPos(position.window, NULL, position.x, position.y,
                position.width, position.height, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }

    FitListColumns(g_hListData);
    RedrawWindow(hWnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

// 窗口过程声明
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);

// 入口点
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    // 初始化公共控件
    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icc.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icc);

    // 注册窗口类
    WNDCLASSEX wc = { 0 };
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"FuelCalculatorClass";

    if (!RegisterClassEx(&wc)) return 0;

    // 创建窗口
    g_hWnd = CreateWindowEx(0, L"FuelCalculatorClass", L"Fuel Consumption Calculator",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 800, 500, NULL, NULL, hInstance, NULL);

    if (!g_hWnd) return 0;

    ShowWindow(g_hWnd, nCmdShow);
    UpdateWindow(g_hWnd);

    // 消息循环
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    FreeRecords();
    return (int)msg.wParam;
}

// 窗口过程
LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        // 创建顶部路径与操作控件
        g_hPathLabel = CreateWindow(L"STATIC", L"CSV File Path:", WS_CHILD | WS_VISIBLE,
            10, 10, 100, 25, hWnd, NULL, GetModuleHandle(NULL), NULL);
        g_hEditPath = CreateWindow(L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_READONLY,
            120, 10, 380, 25, hWnd, (HMENU)ID_EDIT_PATH, GetModuleHandle(NULL), NULL);
        g_hBtnImport = CreateWindow(L"BUTTON", L"Import CSV", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            510, 10, 100, 25, hWnd, (HMENU)ID_BTN_IMPORT, GetModuleHandle(NULL), NULL);
        g_hBtnOpenFolder = CreateWindow(L"BUTTON", L"Open CSV Folder", WS_CHILD | WS_VISIBLE | WS_DISABLED | BS_PUSHBUTTON,
            620, 10, 160, 25, hWnd, (HMENU)ID_BTN_OPEN_FOLDER, GetModuleHandle(NULL), NULL);

        // 创建ListView显示数据
        g_hListData = CreateWindow(WC_LISTVIEW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | LVS_REPORT | LVS_SINGLESEL,
            10, 50, 770, 300, hWnd, (HMENU)ID_LIST_DATA, GetModuleHandle(NULL), NULL);
        ListView_SetExtendedListViewStyle(g_hListData, LVS_EX_DOUBLEBUFFER);
        HWND listHeader = ListView_GetHeader(g_hListData);
        if (listHeader) {
            const LONG_PTR headerStyle = GetWindowLongPtr(listHeader, GWL_STYLE);
            SetWindowLongPtr(listHeader, GWL_STYLE, headerStyle & ~static_cast<LONG_PTR>(HDS_FULLDRAG));
        }

        // 设置ListView列
        LVCOLUMN lvc;
        lvc.mask = LVCF_TEXT | LVCF_WIDTH;
        lvc.pszText = (LPWSTR)L"Mileage(km)";
        lvc.cx = 370;
        ListView_InsertColumn(g_hListData, 0, &lvc);
        lvc.pszText = (LPWSTR)L"Amount(Yuan)";
        lvc.cx = 370;
        ListView_InsertColumn(g_hListData, 1, &lvc);

        // 创建结果显示区域
        g_hStaticResult = CreateWindow(L"STATIC", L"Average: Not calculated", WS_CHILD | WS_VISIBLE | SS_CENTER,
            10, 370, 780, 30, hWnd, (HMENU)ID_STATIC_RESULT, GetModuleHandle(NULL), NULL);
        // 设置字体稍大
        HFONT hFont = CreateFont(16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            DEFAULT_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        SendMessage(g_hStaticResult, WM_SETFONT, (WPARAM)hFont, TRUE);
        LayoutControls(hWnd);
        break;
    }

    case WM_SIZE:
        LayoutControls(hWnd);
        return 0;

    case WM_GETMINMAXINFO: {
        MINMAXINFO* limits = reinterpret_cast<MINMAXINFO*>(lParam);
        limits->ptMinTrackSize.x = 640;
        limits->ptMinTrackSize.y = 360;
        return 0;
    }

    case WM_NOTIFY: {
        NMHDR* header = reinterpret_cast<NMHDR*>(lParam);
        if (header && header->hwndFrom == ListView_GetHeader(g_hListData) &&
            (header->code == HDN_BEGINTRACKA || header->code == HDN_BEGINTRACKW)) {
            const NMHEADER* notification = reinterpret_cast<const NMHEADER*>(lParam);
            if (notification->iItem == 1) return TRUE;
            BeginListColumnResize(g_hListData, notification->iItem);
        }
        if (header && header->hwndFrom == ListView_GetHeader(g_hListData) &&
            (header->code == HDN_TRACKA || header->code == HDN_TRACKW)) {
            TrackListColumnDivider(g_hListData, reinterpret_cast<NMHEADER*>(lParam));
            return 0;
        }
        if (header && header->hwndFrom == ListView_GetHeader(g_hListData) &&
            (header->code == HDN_ENDTRACKA || header->code == HDN_ENDTRACKW)) {
            FinishListColumnResize(g_hListData);
            return 0;
        }
        break;
    }

    case WM_COMMAND: {
        switch (LOWORD(wParam)) {
        case ID_BTN_IMPORT:
            ImportCSV(hWnd);
            break;
        case ID_BTN_OPEN_FOLDER:
            OpenCsvFolder(hWnd);
            break;
        }
        break;
    }

    case WM_DESTROY:
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hWnd, msg, wParam, lParam);
    }
    return 0;
}

