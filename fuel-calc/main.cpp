// 油费计算器
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <commdlg.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <roapi.h>
#include <commctrl.h>
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "runtimeobject.lib")
// LVS_EX_DOUBLEBUFFER 需要第 6 版公共控件。
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

// 控件ID
#define ID_BTN_IMPORT 1001
#define ID_EDIT_PATH  1003
#define ID_LIST_DATA  1004
#define ID_STATIC_RESULT 1005
#define ID_BTN_OPEN_FOLDER 1006
#define ID_LANGUAGE 1007
#define ID_SOURCE 1008
#define ID_THEME 1009
#define ID_RATE 1010
// 将数据类型与逻辑拆到单独文件
#include "fuel.h"
#include "language.h"
#include "rates.h"

// 全局变量（在此定义，fuel.h 中为 extern 声明）
HWND g_hWnd, g_hEditPath, g_hListData, g_hStaticResult, g_hBtnOpenFolder;
static HWND g_hPathLabel, g_hBtnImport, g_hLanguage;
static HWND g_hSource, g_hTheme, g_hRate;
static HWND g_tip;
static std::wstring g_tipText;
static std::wstring g_source, g_rateStatus, g_rateAttribution;
static DWORD g_localDistance = 1, g_localCurrency = 1;
static bool g_sourceMiles = false;
static DWORD g_theme = 0;
static lang::Language g_preference = lang::Language::System;
static constexpr LPCWSTR settingsKey = L"Software\\FuelCalc";
WCHAR g_szFilePath[MAX_PATH] = { 0 };

std::vector<FuelRecord> g_records;
static double g_listLeftColumnRatio = 0.5;
static bool g_updatingColumns = false;

namespace ui {
static bool dark = false;
static COLORREF canvas, sheet, ink, secondary, stripe;
constexpr COLORREF slate = RGB(42, 64, 90);
constexpr COLORREF teal = RGB(0, 109, 108);
constexpr COLORREF rule = RGB(132, 154, 179);
constexpr int headerHeight = 38;
static HFONT regular, semibold, resultFont, statusFont;
static HBRUSH fieldBrush, canvasBrush;

static void ApplyTheme(HWND wnd) {
    DWORD light = 1, bytes = sizeof(light);
    RegGetValue(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &bytes);
    dark = g_theme == 2 || (g_theme == 0 && !light);
    canvas = dark ? RGB(18,26,38) : RGB(223,231,240);
    sheet = dark ? RGB(29,41,57) : RGB(241,245,250);
    stripe = dark ? RGB(35,50,68) : RGB(229,237,246);
    ink = dark ? RGB(231,240,249) : RGB(28,48,70);
    secondary = dark ? RGB(185,206,223) : slate;
    DeleteObject(fieldBrush);
    DeleteObject(canvasBrush);
    fieldBrush = CreateSolidBrush(sheet);
    canvasBrush = CreateSolidBrush(canvas);
    BOOL useDark = dark;
    DwmSetWindowAttribute(wnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDark, sizeof(useDark));
    ListView_SetBkColor(g_hListData, sheet);
    ListView_SetTextBkColor(g_hListData, sheet);
    ListView_SetTextColor(g_hListData, ink);
    RedrawWindow(wnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

static HFONT Font(int size, int weight) {
    return CreateFont(-size, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

static void Fill(HDC dc, RECT rect, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, GetStockBrush(DC_BRUSH));
}

static void Label(HDC dc, RECT rect, LPCWSTR text, HFONT font, COLORREF color, UINT align = DT_LEFT) {
    SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawText(dc, text, -1, &rect, align | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
}

static void Button(const NMCUSTOMDRAW& draw) {
    HDC dc = draw.hdc;
    const int saved = SaveDC(dc);
    const bool primary = draw.hdr.hwndFrom == g_hBtnImport;
    const bool disabled = !IsWindowEnabled(draw.hdr.hwndFrom);
    const bool hot = draw.uItemState & CDIS_HOT;
    const bool down = draw.uItemState & CDIS_SELECTED;
    const COLORREF background = primary ? (down ? RGB(0, 79, 80) : hot ? RGB(0, 127, 124) : teal)
        : dark ? (disabled ? RGB(26,35,48) : down ? slate : hot ? RGB(48,68,91) : stripe)
        : disabled ? RGB(210, 220, 232) : down ? RGB(193, 213, 226) : hot ? RGB(250, 252, 255) : sheet;
    RECT r = draw.rc;
    Fill(dc, r, canvas);
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SelectObject(dc, GetStockObject(NULL_PEN));
    SetDCBrushColor(dc, background);
    RoundRect(dc, r.left, r.top, r.right + 1, r.bottom + 1, 12, 12);
    WCHAR text[64];
    GetWindowText(draw.hdr.hwndFrom, text, _countof(text));
    HFONT font = semibold;
    if (draw.hdr.hwndFrom == g_hSource) {
        SIZE size = {};
        SelectObject(dc, font);
        GetTextExtentPoint32(dc, text, lstrlen(text), &size);
        if (size.cx > r.right - 12) font = statusFont;
    }
    if (draw.hdr.hwndFrom == g_hTheme) {
        const int x = r.right / 2, y = r.bottom / 2;
        const COLORREF accent = dark ? RGB(112,222,208) : teal;
        SetDCBrushColor(dc, accent);
        if (g_theme == 0) {
            RoundRect(dc, x-11, y-9, x+12, y+7, 5, 5);
            Fill(dc, {x-9,y-7,x+9,y+4}, background);
            Fill(dc, {x-1,y+6,x+1,y+9}, accent);
            Fill(dc, {x-6,y+9,x+6,y+11}, accent);
        } else if (g_theme == 1) {
            Ellipse(dc, x-6,y-6,x+7,y+7);
            const POINT rays[] = {{0,10},{7,7},{10,0},{7,-7},{0,-10},{-7,-7},{-10,0},{-7,7}};
            for (auto p : rays) Ellipse(dc,x+p.x-1,y+p.y-1,x+p.x+3,y+p.y+3);
        } else {
            Ellipse(dc, x-10,y-10,x+11,y+11);
            SetDCBrushColor(dc, background);
            Ellipse(dc, x-4,y-13,x+14,y+5);
        }
    } else Label(dc, r, text, font, primary ? RGB(255,255,255) :
        disabled ? (dark ? RGB(144,161,182) : RGB(90,109,131)) : ink, DT_CENTER);
    if (draw.uItemState & CDIS_FOCUS) {
        InflateRect(&r, -4, -4);
        DrawFocusRect(dc, &r);
    }
    RestoreDC(dc, saved);
}

static void Header(HWND header, HDC dc) {
    const int saved = SaveDC(dc);
    RECT r;
    GetClientRect(header, &r);
    Fill(dc, r, slate);
    for (int i = 0; i < 2; ++i) {
        RECT cell;
        Header_GetItemRect(header, i, &cell);
        cell.left += 8;
        cell.right -= 8;
        WCHAR text[64] = {};
        HDITEM item = {};
        item.mask = HDI_TEXT;
        item.pszText = text;
        item.cchTextMax = _countof(text);
        Header_GetItem(header, i, &item);
        Label(dc, cell, text, semibold, RGB(246,250,255));
    }
    const int x = ListView_GetColumnWidth(g_hListData, 0);
    Fill(dc, {x-1,0,x+1,r.bottom}, RGB(167,191,214));
    Fill(dc, {x-2,9,x+2,r.bottom-9}, RGB(109,231,213));
    RestoreDC(dc, saved);
}

static LRESULT DrawList(NMLVCUSTOMDRAW& draw) {
    switch (draw.nmcd.dwDrawStage) {
    case CDDS_PREPAINT:
        return CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;
    case CDDS_ITEMPREPAINT:
        draw.clrTextBk = draw.nmcd.dwItemSpec % 2 ? stripe : sheet;
        return CDRF_DODEFAULT;
    case CDDS_POSTPAINT: {
        RECT r;
        GetClientRect(g_hListData, &r);
        const int x = ListView_GetColumnWidth(g_hListData, 0);
        Fill(draw.nmcd.hdc, {x-1,headerHeight,x,r.bottom}, rule);
        break;
    }
    }
    return CDRF_DODEFAULT;
}
}

static int ListClientWidth(HWND list) {
    RECT client = {};
    GetClientRect(list, &client);
    return client.right - client.left;
}

// 窗口最小宽度为 640，每栏至少占四分之一，缩放时仍可保持原比例。
static constexpr double kMinColumnRatio = 0.25;

static void FitListColumns(HWND list, int width) {
    if (width <= 0) return;

    // 只在用户拖动时保存比例，避免反复缩放累积像素舍入误差。
    const int left = static_cast<int>(width * g_listLeftColumnRatio + 0.5);
    const int right = width - left;
    const int oldLeft = ListView_GetColumnWidth(list, 0);
    const int oldRight = ListView_GetColumnWidth(list, 1);
    if (left == oldLeft && right == oldRight) return;

    // 先缩小再扩大，避免两次设置之间临时超出客户区。
    const bool wasUpdating = g_updatingColumns;
    g_updatingColumns = true;
    if (right < oldRight) ListView_SetColumnWidth(list, 1, right);
    if (left != oldLeft) ListView_SetColumnWidth(list, 0, left);
    if (right > oldRight) ListView_SetColumnWidth(list, 1, right);
    g_updatingColumns = wasUpdating;

    if (!wasUpdating) {
        RedrawWindow(list, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
    }
}

// 设置列宽可能同步触发绘制。等两列就位后再统一刷新，保留上一帧。
static bool DeferColumnPaint(HWND window, UINT msg) {
    if (!g_updatingColumns) return false;
    if (msg == WM_PAINT) return ValidateRect(window, nullptr) != FALSE;
    return msg == WM_ERASEBKGND;
}

static LRESULT CALLBACK HoverProc(HWND control, UINT message, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    static HWND active;
    static int row = -1, column = -1;
    TOOLINFO tool{sizeof(tool)};
    tool.hwnd = GetParent(control);
    tool.uId = 1;
    tool.uFlags = TTF_TRACK | TTF_ABSOLUTE;
    if (message == WM_MOUSEMOVE || message == WM_MOUSEHOVER) {
        LVHITTESTINFO hit{};
        hit.pt = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
        int next = control == g_hListData ? ListView_SubItemHitTest(control, &hit) : 0;
        if (message == WM_MOUSEMOVE) {
            if (active != control || next != row || hit.iSubItem != column) {
                SendMessage(g_tip, TTM_TRACKACTIVATE, FALSE, reinterpret_cast<LPARAM>(&tool));
                active = control;
                row = next;
                column = hit.iSubItem;
                TRACKMOUSEEVENT event{sizeof(event), TME_HOVER | TME_LEAVE, control, 450};
                TrackMouseEvent(&event);
            }
        } else if (active == control && next >= 0 && next == row && hit.iSubItem == column && !g_records.empty()) {
            try {
                g_tipText = control == g_hListData ? ExactCell(row, column) : ExactSummary();
                if (!g_tipText.empty()) {
                    tool.lpszText = g_tipText.data();
                    SendMessage(g_tip, TTM_UPDATETIPTEXT, 0, reinterpret_cast<LPARAM>(&tool));
                    POINT pt;
                    GetCursorPos(&pt);
                    SendMessage(g_tip, TTM_TRACKPOSITION, 0, MAKELPARAM(pt.x + 12, pt.y + 18));
                    SendMessage(g_tip, TTM_TRACKACTIVATE, TRUE, reinterpret_cast<LPARAM>(&tool));
                }
            } catch (const std::bad_alloc&) {}
        }
    } else if (active == control && (message == WM_MOUSELEAVE || message == WM_MOUSEWHEEL ||
        message == WM_VSCROLL || message == WM_LBUTTONDOWN || message == WM_KEYDOWN ||
        message == WM_SIZE || message == WM_SETTEXT || message == LVM_DELETEALLITEMS || message == LVM_SETITEMTEXT)) {
        active = nullptr;
        SendMessage(g_tip, TTM_TRACKACTIVATE, FALSE, reinterpret_cast<LPARAM>(&tool));
    }
    return DefSubclassProc(control, message, w, l);
}

static LRESULT CALLBACK ListProc(HWND list, UINT msg, WPARAM wParam, LPARAM lParam,
    UINT_PTR, DWORD_PTR) {
    if (DeferColumnPaint(list, msg)) return msg == WM_ERASEBKGND;
    // 禁止 Ctrl + 小键盘加号触发系统按内容自动调整列宽。
    if (msg == WM_KEYDOWN && wParam == VK_ADD && (GetKeyState(VK_CONTROL) & 0x8000)) return 0;
    if (msg == WM_STYLECHANGING && wParam == GWL_STYLE) {
        reinterpret_cast<STYLESTRUCT*>(lParam)->styleNew &= ~WS_HSCROLL;
    }
    if (msg == WM_WINDOWPOSCHANGING) {
        // 缩小时先收窄列，避免列表按旧列宽创建水平滚动条。
        const auto* pos = reinterpret_cast<const WINDOWPOS*>(lParam);
        if (!(pos->flags & SWP_NOSIZE)) {
            RECT bounds = {};
            GetWindowRect(list, &bounds);
            const int delta = pos->cx - (bounds.right - bounds.left);
            if (delta < 0) FitListColumns(list, ListClientWidth(list) + delta);
        }
    }
    // 导入数据时垂直滚动条的出现或消失也会改变可用宽度。
    const LRESULT result = DefSubclassProc(list, msg, wParam, lParam);
    if (msg == WM_SIZE) {
        const int width = ListClientWidth(list);
        FitListColumns(list, width);
        // 纵向滚动条刚出现时，控件可能仍保留旧的水平滚动范围。
        if (width > 0 && (GetWindowLong(list, GWL_STYLE) & WS_HSCROLL)) {
            SetScrollRange(list, SB_HORZ, 0, 0, TRUE);
        }
    }
    return result;
}

static int HitDivider(HWND header, POINT point) {
    HDHITTESTINFO hit = {};
    hit.pt = point;
    const int column = static_cast<int>(SendMessage(header, HDM_HITTEST, 0, reinterpret_cast<LPARAM>(&hit)));
    return (hit.flags & (HHT_ONDIVIDER | HHT_ONDIVOPEN)) ? column : -1;
}

static LRESULT CALLBACK HeaderProc(HWND header, UINT msg, WPARAM wParam, LPARAM lParam,
    UINT_PTR, DWORD_PTR) {
    if (DeferColumnPaint(header, msg)) return msg == WM_ERASEBKGND;
    static bool dragging = false;
    static int grabOffset = 0;
    HWND list = GetParent(header);
    switch (msg) {
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PRINTCLIENT:
        ui::Header(header, reinterpret_cast<HDC>(wParam));
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC target = BeginPaint(header, &ps);
        RECT r;
        GetClientRect(header, &r);
        HDC buffer = nullptr;
        HPAINTBUFFER paint = BeginBufferedPaint(target, &r, BPBF_TOPDOWNDIB, nullptr, &buffer);
        ui::Header(header, paint ? buffer : target);
        if (paint) EndBufferedPaint(paint, TRUE);
        EndPaint(header, &ps);
        return 0;
    }
    case HDM_LAYOUT: {
        const LRESULT ok = DefSubclassProc(header, msg, wParam, lParam);
        if (ok) {
            auto* layout = reinterpret_cast<HDLAYOUT*>(lParam);
            layout->prc->top += ui::headerHeight - layout->pwpos->cy;
            layout->pwpos->cy = ui::headerHeight;
        }
        return ok;
    }
    case WM_SETCURSOR: {
        POINT point;
        GetCursorPos(&point);
        ScreenToClient(header, &point);
        if (HitDivider(header, point) == 1) {
            SetCursor(LoadCursor(NULL, IDC_ARROW));
            return TRUE;
        }
        break;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        // 接管分隔线，避免表头默认行为单独修改某一列。
        POINT point = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        const int column = HitDivider(header, point);
        if (column < 0) break;
        if (column == 0) {
            grabOffset = point.x - ListView_GetColumnWidth(list, 0);
            dragging = true;
            SetCapture(header);
        }
        return 0;
    }
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
        if (dragging) {
            const int width = ListClientWidth(list);
            if (width > 0) {
                const int left = GET_X_LPARAM(lParam) - grabOffset;
                if (left != ListView_GetColumnWidth(list, 0)) {
                    g_listLeftColumnRatio = std::clamp(static_cast<double>(left) / width,
                        kMinColumnRatio, 1.0 - kMinColumnRatio);
                    FitListColumns(list, width);
                }
            }
            if (msg == WM_LBUTTONUP) ReleaseCapture();
            return 0;
        }
        break;
    case WM_CAPTURECHANGED:
        dragging = false;
        break;
    }
    return DefSubclassProc(header, msg, wParam, lParam);
}

static void LayoutControls(HWND hWnd) {
    RECT client = {};
    if (!GetClientRect(hWnd, &client)) return;

    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) return;

    const int margin = 18;
    const int topY = 18;
    const int topHeight = 36;
    const int buttonGap = 10;
    const int importWidth = 108;
    const int folderWidth = 118;
    const int languageWidth = 110;
    const int languageX = width - margin - languageWidth;
    const int folderX = languageX - buttonGap - folderWidth;
    const int importX = folderX - buttonGap - importWidth;
    const int pathX = 106;
    const int pathWidth = (importX - buttonGap) - pathX;

    const int bottomY = height - 116;
    const int sourceWidth = 214;
    const int themeWidth = 44;
    const int listY = 70;
    const int listHeight = (bottomY - 15 > listY) ? bottomY - 15 - listY : 0;
    struct ControlPosition { HWND window; int x; int y; int width; int height; };
    const ControlPosition positions[] = {
        { g_hPathLabel, margin, topY, pathX - margin - buttonGap, topHeight },
        { g_hEditPath, pathX + 10, topY + 8, pathWidth - 20, 20 },
        { g_hBtnImport, importX, topY, importWidth, topHeight },
        { g_hBtnOpenFolder, folderX, topY, folderWidth, topHeight },
        { g_hLanguage, languageX, topY, languageWidth, topHeight },
        { g_hListData, margin, listY, width - margin * 2, listHeight },
        { g_hStaticResult, margin, bottomY, width - margin * 2, 62 },
        { g_hSource, margin, height - 46, sourceWidth, 34 },
        { g_hRate, margin + sourceWidth + 6, height - 47, width - 2 * margin - sourceWidth - themeWidth - 12, 38 },
        { g_hTheme, width - margin - themeWidth, height - 46, themeWidth, 34 }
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

    FitListColumns(g_hListData, ListClientWidth(g_hListData));
    RedrawWindow(hWnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

static bool useHistory=false;
static void RefreshAmounts(HWND wnd, bool newFile = false) {
    const auto local = fx::LocalUnits(lang::current, lang::region);
    const bool miles = g_localDistance ? local.miles : g_sourceMiles;
    const std::wstring target = g_localCurrency ? local.currency : g_source;
    const bool mixed=std::any_of(g_records.begin(),g_records.end(),[](const auto& row){return !row.currency.empty() && row.currency!=g_source;});
    if(newFile) fx::ResetHistory();
    const bool dated=useHistory && (target!=g_source || mixed) && !g_records.empty();
    auto quote=fx::Get(g_source,dated || mixed ? g_source : target);
    if(mixed && !g_localCurrency) {
        ApplyHistory(g_source,L"");
        quote.available=false;
        quote.status=lang::mixed();
    } else if(mixed && !dated) {
        quote.available=ApplyHistory(g_source,target,true);
        quote.status=lang::mixed();
    } else if(dated) {
        quote.available=ApplyHistory(g_source,target);
        quote.status=quote.available ? lang::historical() : (fx::HistoryBusy()?lang::fetching():lang::originalOnly());
        quote.attribution=L"Currency API";
    } else if(!g_records.empty() && !g_records.front().historical.empty()) ApplyHistory(g_source,L"");
    if (!SetDisplayRate(g_hListData, quote.available ? target : (mixed?L"MIX":g_source), quote.toRate, quote.fromRate, miles, g_sourceMiles)) {
        SetWindowText(g_hStaticResult, lang::resources());
        return;
    }
    g_rateStatus = quote.status;
    g_rateAttribution = quote.attribution;
    SetWindowText(g_hSource, (std::wstring(g_sourceMiles ? L"CSV · mi · " : L"CSV · km · ") +
        (mixed ? lang::mixed() : fx::CurrencyName(g_source)) + L" ▾").c_str());
    SetWindowText(g_hRate, g_rateStatus.c_str());
    ShowWindow(g_hRate, g_rateStatus.empty() ? SW_HIDE : SW_SHOWNA);
    LVCOLUMN column = {};
    column.mask = LVCF_TEXT;
    column.pszText = const_cast<LPWSTR>(miles ? lang::mileHeading() : lang::mileage());
    ListView_SetColumn(g_hListData, 0, &column);
    auto amount = AmountHeading();
    column.pszText = amount.data();
    ListView_SetColumn(g_hListData, 1, &column);
    if (newFile && !AddToListView(g_hListData, g_records))
        MessageBox(wnd, lang::incomplete(), lang::warning(), MB_OK | MB_ICONWARNING);
    if (g_records.empty()) SetWindowText(g_hStaticResult, lang::prompt());
    else CalculateAvg(wnd);
}

static void OnImported(HWND wnd, LPCWSTR source, bool sourceMiles) {
    g_source = source;
    g_sourceMiles = sourceMiles;
    RefreshAmounts(wnd, true);
}

static void ApplyLanguage(HWND wnd) {
    lang::current = g_preference == lang::Language::System
        ? lang::Resolve(GetUserDefaultUILanguage()) : g_preference;
    SetWindowText(wnd, lang::title());
    SetWindowText(g_hPathLabel, lang::file());
    if (!g_szFilePath[0]) SetWindowText(g_hEditPath, lang::empty());
    SetWindowText(g_hBtnImport, lang::importCsv());
    SetWindowText(g_hBtnOpenFolder, lang::folder());
    WCHAR caption[32];
    swprintf_s(caption, L"%s  ▾", lang::names[static_cast<DWORD>(lang::current)]);
    SetWindowText(g_hLanguage, caption);
    SetWindowText(g_hTheme, g_theme == 0 ? lang::automatic() : g_theme == 1 ? lang::light() : lang::dark());
    RefreshAmounts(wnd);
    RedrawWindow(wnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

static void ChooseSource(HWND wnd) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    constexpr UINT kmId = 101, miId = 102;
    auto exports=CreatePopupMenu();
    AppendMenu(exports,MF_STRING,112,lang::exportFile());
    AppendMenu(exports,MF_STRING,113,lang::privateFile());
    AppendMenu(exports,MF_STRING,114,lang::numericFile());
    AppendMenu(exports,MF_STRING,115,(std::wstring(lang::privateFile())+L" + "+lang::numericFile()).c_str());
    AppendMenu(menu,MF_POPUP|(g_records.empty()?MF_GRAYED:0),reinterpret_cast<UINT_PTR>(exports),lang::exportFile());
    AppendMenu(menu,MF_STRING,109,lang::cacheList());
    AppendMenu(menu,MF_STRING,110,lang::refreshDays());
    AppendMenu(menu,MF_STRING,111,lang::clearDays());
    AppendMenu(menu,MF_SEPARATOR,0,nullptr);
    AppendMenu(menu,MF_STRING|(g_records.empty()?MF_GRAYED:0),107,lang::fleet());
    AppendMenu(menu,MF_STRING|(g_records.empty()||g_records.front().historical.empty()?MF_GRAYED:0),108,lang::audit());
    AppendMenu(menu,MF_STRING|(useHistory?MF_CHECKED:0),106,lang::historical());
    AppendMenu(menu, MF_STRING, 105, (std::wstring(lang::importCsv()) + L" · " + lang::csvFormats()).c_str());
    AppendMenu(menu, MF_STRING | (g_records.empty() ? MF_GRAYED : 0), 103, lang::csvFormats());
    AppendMenu(menu, MF_STRING | (HasCsvIssues() ? 0 : MF_GRAYED), 104, lang::csvErrors());
    AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenu(menu, MF_STRING | MF_DISABLED, 0, lang::sourceDistance());
    AppendMenu(menu, MF_STRING, kmId, (std::wstring(lang::kilometres()) + L" (km)").c_str());
    AppendMenu(menu, MF_STRING, miId, (std::wstring(lang::miles()) + L" (mi)").c_str());
    CheckMenuRadioItem(menu, kmId, miId, g_sourceMiles ? miId : kmId, MF_BYCOMMAND);
    AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenu(menu, MF_STRING | MF_DISABLED, 0, lang::source());
    for (UINT i = 0; i < _countof(fx::codes); ++i) {
        std::wstring label = std::wstring(fx::currencyNames[i]()) + L" (" + fx::codes[i] + L")";
        AppendMenu(menu, MF_STRING | (fx::codes[i] == g_source ? MF_CHECKED : 0), i+1, label.c_str());
    }
    RECT r;
    GetWindowRect(g_hSource, &r);
    if(!g_records.empty() && g_records.front().explicitUnit) {
        EnableMenuItem(menu,kmId,MF_BYCOMMAND|MF_GRAYED);
        EnableMenuItem(menu,miId,MF_BYCOMMAND|MF_GRAYED);
    }
    if(!g_records.empty() && !g_records.front().currency.empty())
        for(UINT i=1;i<=_countof(fx::codes);++i) EnableMenuItem(menu,i,MF_BYCOMMAND|MF_GRAYED);
    const UINT id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_BOTTOMALIGN |
        TPM_LEFTALIGN, r.left, r.top, 0, wnd, nullptr);
    DestroyMenu(menu);
    if(id>=112 && id<=115){ExportResults(wnd,g_source,g_rateStatus+L" "+g_rateAttribution,id==113 || id==115,id>=114);return;}
    if(id==109){ShowHistoryCache(wnd);return;}
    if(id==110){fx::RefreshDays();ShowHistoryCache(wnd);return;}
    if(id==111){
        if(MessageBoxW(wnd,lang::clearDays(),lang::cacheList(),MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES){
            if(!fx::ClearDays()) MessageBoxW(wnd,lang::unavailable(),lang::cacheList(),MB_ICONWARNING);
            useHistory=false;
            RefreshAmounts(wnd);
        }
        return;
    }
    if(id==107 || id==108){ShowFleet(wnd,id==108);return;}
    if(id==106){useHistory=!useHistory; fx::ResetHistory(); RefreshAmounts(wnd); return;}
    if (id == 105) { ImportCSV(wnd,OnImported,nullptr,true); return; }
    if (id == 103 || id == 104) {
        ReviewCSV(wnd, id == 104, [](HWND owner, LPCWSTR source, bool miles) {
            if (source) { g_source=source; g_sourceMiles=miles; }
            RefreshAmounts(owner, true);
        });
        return;
    }
    if (id == kmId || id == miId) {
        if(!g_records.empty() && g_records.front().explicitUnit) return;
        g_sourceMiles = id == miId;
    }
    else if (id && id <= _countof(fx::codes)) {
        if(!g_records.empty() && !g_records.front().currency.empty()) return;
        g_source = fx::codes[id - 1];
    }
    else return;
    RefreshAmounts(wnd);
}

static void ChooseLanguage(HWND wnd) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    for (UINT i = 0; i < _countof(lang::names); ++i) {
        AppendMenu(menu, MF_STRING, i + 1, i ? lang::names[i] : lang::system());
    }
    CheckMenuRadioItem(menu, 1, _countof(lang::names), static_cast<UINT>(g_preference) + 1, MF_BYCOMMAND);
    RECT r;
    constexpr UINT distanceId = 101, currencyId = 102;
    AppendMenu(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenu(menu, MF_STRING | (g_localDistance ? MF_CHECKED : 0), distanceId, lang::localDistance());
    AppendMenu(menu, MF_STRING | (g_localCurrency ? MF_CHECKED : 0), currencyId, lang::localCurrency());
    GetWindowRect(g_hLanguage, &r);
    const UINT id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_NONOTIFY,
        r.right, r.bottom, 0, wnd, nullptr);
    DestroyMenu(menu);
    if (id == distanceId || id == currencyId) {
        DWORD& option = id == distanceId ? g_localDistance : g_localCurrency;
        option = !option;
        RegSetKeyValue(HKEY_CURRENT_USER, settingsKey, id == distanceId ? L"LocalDistance" : L"LocalCurrency",
            REG_DWORD, &option, sizeof(option));
        RefreshAmounts(wnd);
        return;
    }
    if (!id || id > _countof(lang::names)) return;
    const DWORD value = id - 1;
    g_preference = static_cast<lang::Language>(value);
    RegSetKeyValue(HKEY_CURRENT_USER, settingsKey, L"Language", REG_DWORD, &value, sizeof(value));
    ApplyLanguage(wnd);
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
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"FuelCalculatorClass";

    if (!RegisterClassEx(&wc)) return 0;

    const HRESULT runtime = RoInitialize(RO_INIT_SINGLETHREADED);
    // 创建窗口
    g_hWnd = CreateWindowEx(0, L"FuelCalculatorClass", L"",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 800, 500, NULL, NULL, hInstance, NULL);

    if (!g_hWnd) return 0;

    BufferedPaintInit();
    ShowWindow(g_hWnd, nCmdShow);
    UpdateWindow(g_hWnd);

    // 消息循环
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    BufferedPaintUnInit();
    fx::Close();
    if (SUCCEEDED(runtime)) RoUninitialize();
    FreeRecords();
    return (int)msg.wParam;
}

// 窗口过程
LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        lang::region = fx::UserRegion();
        const auto defaults = fx::LocalUnits(lang::Resolve(GetUserDefaultUILanguage()), lang::region);
        g_source = defaults.currency;
        g_sourceMiles = defaults.miles;
        auto preference = [](LPCWSTR name) -> DWORD {
            DWORD enabled = 1, bytes = sizeof(enabled);
            return RegGetValue(HKEY_CURRENT_USER, settingsKey, name, RRF_RT_REG_DWORD, nullptr,
                &enabled, &bytes) != ERROR_SUCCESS || enabled != 0;
        };
        g_localDistance = preference(L"LocalDistance");
        g_localCurrency = preference(L"LocalCurrency");
        DWORD themeBytes = sizeof(g_theme);
        if (RegGetValue(HKEY_CURRENT_USER, settingsKey, L"Theme", RRF_RT_REG_DWORD,
            nullptr, &g_theme, &themeBytes) != ERROR_SUCCESS || g_theme > 2) g_theme = 0;
        DWORD value = 0, bytes = sizeof(value);
        if (RegGetValue(HKEY_CURRENT_USER, settingsKey, L"Language", RRF_RT_REG_DWORD,
            nullptr, &value, &bytes) == ERROR_SUCCESS && value < _countof(lang::names)) {
            g_preference = static_cast<lang::Language>(value);
        }
        // 创建顶部路径与操作控件
        g_hPathLabel = CreateWindow(L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE,
            10, 10, 100, 25, hWnd, NULL, GetModuleHandle(NULL), NULL);
        g_hEditPath = CreateWindow(L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_READONLY,
            120, 10, 380, 25, hWnd, (HMENU)ID_EDIT_PATH, GetModuleHandle(NULL), NULL);
        g_hBtnImport = CreateWindow(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            510, 10, 100, 25, hWnd, (HMENU)ID_BTN_IMPORT, GetModuleHandle(NULL), NULL);
        g_hBtnOpenFolder = CreateWindow(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_DISABLED | BS_PUSHBUTTON,
            620, 10, 160, 25, hWnd, (HMENU)ID_BTN_OPEN_FOLDER, GetModuleHandle(NULL), NULL);
        g_hLanguage = CreateWindow(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            0, 0, 0, 0, hWnd, (HMENU)ID_LANGUAGE, GetModuleHandle(NULL), NULL);
        g_hSource = CreateWindow(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            0, 0, 0, 0, hWnd, (HMENU)ID_SOURCE, GetModuleHandle(NULL), NULL);
        g_hTheme = CreateWindow(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            0, 0, 0, 0, hWnd, (HMENU)ID_THEME, GetModuleHandle(NULL), NULL);
        g_hRate = CreateWindow(L"STATIC", L"", WS_CHILD | SS_OWNERDRAW,
            0, 0, 0, 0, hWnd, (HMENU)ID_RATE, GetModuleHandle(NULL), NULL);

        // 创建ListView显示数据
        g_hListData = CreateWindow(WC_LISTVIEW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | LVS_REPORT | LVS_SINGLESEL,
            10, 50, 770, 300, hWnd, (HMENU)ID_LIST_DATA, GetModuleHandle(NULL), NULL);
        ListView_SetExtendedListViewStyle(g_hListData, LVS_EX_DOUBLEBUFFER | LVS_EX_FULLROWSELECT);
        // 设置ListView列
        LVCOLUMN lvc = {};
        lvc.mask = LVCF_WIDTH;
        lvc.cx = 370;
        ListView_InsertColumn(g_hListData, 0, &lvc);
        ListView_InsertColumn(g_hListData, 1, &lvc);
        SetWindowSubclass(g_hListData, ListProc, 1, 0);
        SetWindowSubclass(ListView_GetHeader(g_hListData), HeaderProc, 1, 0);

        // 创建结果显示区域
        g_hStaticResult = CreateWindow(L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_OWNERDRAW | SS_NOTIFY,
            10, 370, 780, 30, hWnd, (HMENU)ID_STATIC_RESULT, GetModuleHandle(NULL), NULL);
        ui::regular = ui::Font(15, FW_NORMAL);
        DragAcceptFiles(hWnd, TRUE);
        g_tip = CreateWindowEx(WS_EX_TOPMOST | WS_EX_NOACTIVATE, TOOLTIPS_CLASS, nullptr,
            WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
            CW_USEDEFAULT, hWnd, nullptr, GetModuleHandle(nullptr), nullptr);
        TOOLINFO tool{sizeof(tool)};
        tool.uFlags = TTF_TRACK | TTF_ABSOLUTE;
        tool.hwnd = hWnd;
        tool.uId = 1;
        tool.lpszText = const_cast<LPWSTR>(L"");
        SendMessage(g_tip, TTM_ADDTOOL, 0, reinterpret_cast<LPARAM>(&tool));
        SendMessage(g_tip, TTM_SETMAXTIPWIDTH, 0, 540);
        SetWindowSubclass(g_hListData, HoverProc, 2, 0);
        SetWindowSubclass(g_hStaticResult, HoverProc, 2, 0);
        ui::semibold = ui::Font(15, FW_SEMIBOLD);
        ui::resultFont = ui::Font(18, FW_SEMIBOLD);
        ui::statusFont = ui::Font(13, FW_NORMAL);
        ui::ApplyTheme(hWnd);
        SendMessage(g_hPathLabel, WM_SETFONT, (WPARAM)ui::semibold, FALSE);
        SendMessage(g_hEditPath, WM_SETFONT, (WPARAM)ui::regular, FALSE);

        SendMessage(g_hListData, WM_SETFONT, (WPARAM)ui::regular, FALSE);
        ApplyLanguage(hWnd);
        SetTimer(hWnd, 1, 500, nullptr);
        SetTimer(hWnd, 2, 3600000, nullptr);
        LayoutControls(hWnd);
        break;
    }

    case WM_DROPFILES: {
        auto drop = reinterpret_cast<HDROP>(wParam);
        WCHAR path[MAX_PATH]{};
        if (DragQueryFile(drop, 0xFFFFFFFF, nullptr, 0) == 1 &&
            DragQueryFile(drop, 0, nullptr, 0) < _countof(path))
            DragQueryFile(drop, 0, path, _countof(path));
        DragFinish(drop);
        if (!ValidDropPath(path)) MessageBox(hWnd, lang::dropCsv(), lang::warning(), MB_ICONWARNING);
        else ImportCSV(hWnd, OnImported, path);
        return 0;
    }
    case WM_TIMER:
        if ((wParam == 1 && fx::Poll()) || (wParam == 2 && g_localCurrency && g_source != fx::LocalUnits(lang::current, lang::region).currency))
            RefreshAmounts(hWnd);
        return 0;
    case WM_ERASEBKGND: {
        RECT r;
        GetClientRect(hWnd, &r);
        FillRect(reinterpret_cast<HDC>(wParam), &r, ui::canvasBrush);
        return TRUE;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hWnd, &ps);
        RECT r;
        GetWindowRect(g_hEditPath, &r);
        MapWindowPoints(nullptr, hWnd, reinterpret_cast<POINT*>(&r), 2);
        InflateRect(&r, 10, 8);
        SelectObject(dc, ui::fieldBrush);
        SelectObject(dc, GetStockObject(DC_PEN));
        SetDCPenColor(dc, ui::dark ? RGB(64,85,109) : RGB(181,197,214));
        RoundRect(dc, r.left, r.top, r.right, r.bottom, 12, 12);
        EndPaint(hWnd, &ps);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        const HDC dc = reinterpret_cast<HDC>(wParam);
        SetTextColor(dc, ui::ink);
        if (reinterpret_cast<HWND>(lParam) == g_hEditPath) {
            if (!g_szFilePath[0]) SetTextColor(dc, ui::dark ? ui::secondary : RGB(84,107,132));
            SetBkColor(dc, ui::sheet);
            return reinterpret_cast<LRESULT>(ui::fieldBrush);
        }
        SetBkColor(dc, ui::canvas);
        return reinterpret_cast<LRESULT>(ui::canvasBrush);
    }
    case WM_NOTIFY: {
        const auto* hdr = reinterpret_cast<NMHDR*>(lParam);
        if (hdr->code != NM_CUSTOMDRAW) break;
        if (hdr->hwndFrom == g_hListData)
            return ui::DrawList(*reinterpret_cast<NMLVCUSTOMDRAW*>(lParam));
        if (hdr->hwndFrom == g_hBtnImport || hdr->hwndFrom == g_hBtnOpenFolder || hdr->hwndFrom == g_hLanguage ||
            hdr->hwndFrom == g_hSource || hdr->hwndFrom == g_hTheme) {
            const auto& draw = *reinterpret_cast<NMCUSTOMDRAW*>(lParam);
            if (draw.dwDrawStage == CDDS_PREPAINT) {
                ui::Button(draw);
                return CDRF_SKIPDEFAULT;
            }
        }
        break;
    }
    case WM_DRAWITEM: {
        if (wParam == ID_RATE) {
            auto& d = *reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
            const int saved = SaveDC(d.hDC);
            RECT r = d.rcItem;
            ui::Fill(d.hDC, r, ui::canvas);
            r.bottom = 19;
            ui::Label(d.hDC, r, g_rateStatus.c_str(), ui::statusFont, ui::ink, DT_CENTER);
            r.top = 19;
            r.bottom = 38;
            ui::Label(d.hDC, r, g_rateAttribution.c_str(), ui::statusFont,
                ui::dark ? RGB(103,221,206) : ui::teal, DT_CENTER);
            RestoreDC(d.hDC, saved);
            return TRUE;
        }
        if (wParam != ID_STATIC_RESULT) break;
        auto& draw = *reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        const int saved = SaveDC(draw.hDC);
        RECT r = draw.rcItem;
        ui::Fill(draw.hDC, r, ui::dark ? RGB(22,62,68) : RGB(201,229,230));
        ui::Fill(draw.hDC, {0,0,4,r.bottom}, ui::teal);
        r.left += 16;
        r.right -= 16;
        WCHAR text[1024] = {};
        GetWindowText(draw.hwndItem, text, _countof(text));
        const int rows = ListView_GetItemCount(g_hListData);
        WCHAR count[48];
        swprintf_s(count, rows == 1 ? lang::one() : lang::many(), rows);
        wcscpy_s(count, lang::FormatNumbers(count).c_str());
        // 保留原始结果文本供辅助功能读取，只在绘制时将汇总数据放到第二行。
        WCHAR* totals = wcsstr(text, lang::total());
        if (totals) {
            *totals = 0;
            totals += 2;
            if (WCHAR* end = wcsrchr(totals, L')')) *end = 0;
        }
        SIZE size = {};
        SelectObject(draw.hDC, ui::resultFont);
        GetTextExtentPoint32(draw.hDC, text, lstrlen(text), &size);
        if (size.cx + 132 < r.right - r.left) {
            ui::Label(draw.hDC, r, count, ui::regular, ui::secondary, DT_RIGHT);
            r.right -= 120;
        }
        if (totals) {
            RECT details = r;
            details.top += 30;
            details.bottom -= 5;
            ui::Label(draw.hDC, details, totals, ui::regular, ui::secondary);
            r.top += 5;
            r.bottom = details.top + 1;
        }
        ui::Label(draw.hDC, r, text, size.cx <= r.right - r.left ? ui::resultFont : ui::regular,
            ui::dark ? RGB(127,239,222) : RGB(8,78,83));
        RestoreDC(draw.hDC, saved);
        return TRUE;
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

    case WM_SETTINGCHANGE: {
        if (!g_theme) ui::ApplyTheme(hWnd);
        const auto region = fx::UserRegion();
        const bool changed = region != lang::region;
        lang::region = region;
        if (changed || (g_preference == lang::Language::System && lang::current != lang::Resolve(GetUserDefaultUILanguage())))
            ApplyLanguage(hWnd);
        return 0;
    }
    case WM_COMMAND: {
        switch (LOWORD(wParam)) {
        case ID_THEME:
            g_theme = (g_theme + 1) % 3;
            RegSetKeyValue(HKEY_CURRENT_USER, settingsKey, L"Theme", REG_DWORD, &g_theme, sizeof(g_theme));
            SetWindowText(g_hTheme, g_theme == 0 ? lang::automatic() : g_theme == 1 ? lang::light() : lang::dark());
            ui::ApplyTheme(hWnd);
            break;
        case ID_SOURCE:
            ChooseSource(hWnd);
            break;
        case ID_LANGUAGE:
            ChooseLanguage(hWnd);
            break;
        case ID_BTN_IMPORT:
            ImportCSV(hWnd, OnImported);
            break;
        case ID_BTN_OPEN_FOLDER:
            OpenCsvFolder(hWnd);
            break;
        }
        break;
    }

    case WM_DESTROY:
        DeleteObject(ui::canvasBrush);
        DeleteObject(ui::statusFont);
        DeleteObject(ui::regular);
        DeleteObject(ui::semibold);
        DeleteObject(ui::resultFont);
        DeleteObject(ui::fieldBrush);
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hWnd, msg, wParam, lParam);
    }
    return 0;
}

