#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../core/automation.h"
#include "../core/mouseActions.h"

#define ID_BTN_ADD_ACTION     1
#define ID_BTN_RUN_ACTIONS    2
#define ID_BTN_DELETE_ACTION  3
#define ID_LIST_ACTIONS       6
#define ID_BTN_MOVE_UP        7
#define ID_BTN_MOVE_DOWN      8

#define ID_SEL_MOUSE          201
#define ID_SEL_KEYBOARD       202
#define ID_SEL_CANCEL         203

#define ID_EDIT_TEXT          301
#define ID_OK_TEXT            302
#define ID_CANCEL_TEXT        303

#define ID_EDIT_DELAY         401
#define ID_OK_DELAY           402
#define ID_CANCEL_DELAY       403

#define ID_EDIT_REPEAT        501
#define ID_OK_REPEAT          502
#define ID_CANCEL_REPEAT      503

#define WM_APP_CAPTURED       (WM_APP + 1)
#define WM_APP_DONE           (WM_APP + 2)

HHOOK hMouseHook = NULL;
HWND g_hwndMain = NULL;
BOOL capturing = FALSE;
POINT capturedPoint = {0};

static int g_actionSelectResult = IDCANCEL;
static int g_delayDialogResult = 800;
static int g_repeatDialogResult = 1;

static HWND g_hHeader = NULL;
static HWND g_hList = NULL;
static HWND g_hGroup = NULL;
static HWND g_btnAdd = NULL;
static HWND g_btnDelete = NULL;
static HWND g_btnRun = NULL;
static HWND g_btnUp = NULL;
static HWND g_btnDown = NULL;

static HFONT g_hFontHeader = NULL;
static HFONT g_hFontControls = NULL;

static COLORREF bgColor = { 0 };

static void SetCtrlFontIf(HWND hCtrl, HFONT hFont)
{
    if (hCtrl && hFont) SendMessageW(hCtrl, WM_SETFONT, (WPARAM)hFont, MAKELPARAM(TRUE,0));
}

// static void LogMessage(const char* msg)
// {
//     FILE* f = fopen("automation.log", "a");
//     if (!f) return;
//     SYSTEMTIME t;
//     GetLocalTime(&t);
//     fprintf(f, "[%04d-%02d-%02d %02d:%02d:%02d] %s\n",
//             t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, msg);
//     fclose(f);
// }

static LRESULT CALLBACK MouseHookProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode >= 0 && wParam == WM_LBUTTONDOWN && capturing)
    {
        MSLLHOOKSTRUCT* mouse = (MSLLHOOKSTRUCT*)lParam;
        capturedPoint = mouse->pt;
        capturing = FALSE;
        if (hMouseHook)
        {
            UnhookWindowsHookEx(hMouseHook);
            hMouseHook = NULL;
        }
        PostMessageW(g_hwndMain, WM_APP_CAPTURED, (WPARAM)capturedPoint.x, (LPARAM)capturedPoint.y);
    }
    return CallNextHookEx(hMouseHook, nCode, wParam, lParam);
}

static void RefreshActionList(HWND hwnd)
{
    HWND hList = g_hList;
    if (!hList) hList = GetDlgItem(hwnd, ID_LIST_ACTIONS);
    if (!hList) return;
    SendMessageW(hList, LB_RESETCONTENT, 0, 0);
    ActionItem* list = GetActions();
    int count = GetActionCount();
    for (int i = 0; i < count; i++)
    {
        wchar_t display[512];
        if (list[i].type == ACTION_CLICK)
            swprintf(display, 512, L"%d. Clique (%d,%d) [%dms]", i + 1, list[i].x, list[i].y, list[i].delay);
        else
            swprintf(display, 512, L"%d. Digitar \"%hs\" [%dms]", i + 1, list[i].text, list[i].delay);
        SendMessageW(hList, LB_ADDSTRING, 0, (LPARAM)display);
    }
}

typedef struct
{
    HWND hwnd;
    int repeats;
} RunParams;

static DWORD WINAPI RunAutomationThread(LPVOID param)
{
    RunParams* p = (RunParams*)param;
    if (!p) return 0;
    HWND hwnd = p->hwnd;
    int repeats = p->repeats;
    if (repeats <= 0) repeats = 1;

    // char logbuf[128];
    // snprintf(logbuf, sizeof(logbuf), "Execução iniciada (repetições=%d)", repeats);
    // LogMessage(logbuf);

    for (int r = 0; r < repeats; ++r)
    {
        RunAutomation(hwnd);
        if (r + 1 < repeats) Sleep(150);
    }

    PostMessageW(hwnd, WM_APP_DONE, 0, 0);
    // LogMessage("Execução concluída");

    free(p);
    return 0;
}

static LRESULT CALLBACK ActionSelectWndProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
        case WM_ERASEBKGND:
        {
            HDC hdc = (HDC)wParam;
            RECT rc; GetClientRect(hwndDlg, &rc);
            HBRUSH hbr = CreateSolidBrush(bgColor);
            FillRect(hdc, &rc, hbr);
            DeleteObject(hbr);
            return 1;
        }
        case WM_CREATE:
        {
            HFONT labelFont = g_hFontControls ? g_hFontControls : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
            HFONT btnFont = g_hFontControls;
            HWND hLabel = CreateWindowW(L"STATIC", L"Escolha o tipo de ação a adicionar:",
                          WS_CHILD | WS_VISIBLE | SS_LEFT, 12, 10, 360, 20, hwndDlg, NULL, NULL, NULL);
            SetCtrlFontIf(hLabel, labelFont);
            HWND b1 = CreateWindowW(L"BUTTON", L"Mouse", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                          20, 38, 100, 34, hwndDlg, (HMENU)ID_SEL_MOUSE, NULL, NULL);
            HWND b2 = CreateWindowW(L"BUTTON", L"Teclado", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                          134, 38, 100, 34, hwndDlg, (HMENU)ID_SEL_KEYBOARD, NULL, NULL);
            HWND b3 = CreateWindowW(L"BUTTON", L"Cancelar", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                          248, 38, 100, 34, hwndDlg, (HMENU)ID_SEL_CANCEL, NULL, NULL);
            SetCtrlFontIf(b1, btnFont);
            SetCtrlFontIf(b2, btnFont);
            SetCtrlFontIf(b3, btnFont);
            return 0;
        }
        case WM_COMMAND:
        {
            switch (LOWORD(wParam))
            {
                case ID_SEL_MOUSE:    g_actionSelectResult = ID_SEL_MOUSE; break;
                case ID_SEL_KEYBOARD: g_actionSelectResult = ID_SEL_KEYBOARD; break;
                case ID_SEL_CANCEL:   g_actionSelectResult = IDCANCEL; break;
                default: return 0;
            }
            DestroyWindow(hwndDlg);
            return 0;
        }
        case WM_CLOSE:
        {
            g_actionSelectResult = IDCANCEL;
            DestroyWindow(hwndDlg);
            return 0;
        }
    }
    return DefWindowProcW(hwndDlg, uMsg, wParam, lParam);
}

static int ShowActionSelectDialog(HWND hwndParent)
{
    const wchar_t CLASS_NAME[] = L"TCC_ActionSelect_Class_styled2";
    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = ActionSelectWndProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassExW(&wc);

    EnableWindow(hwndParent, FALSE);

    int width = 380, height = 110;
    HWND hwndDlg = CreateWindowExW(WS_EX_DLGMODALFRAME,
                   CLASS_NAME,
                   L"Selecionar Tipo de Ação",
                   WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                   CW_USEDEFAULT, CW_USEDEFAULT, width, height,
                   hwndParent, NULL, GetModuleHandle(NULL), NULL);
    if (!hwndDlg)
    {
        EnableWindow(hwndParent, TRUE);
        return IDCANCEL;
    }

    RECT rcParent; GetWindowRect(hwndParent, &rcParent);
    int pw = rcParent.right - rcParent.left;
    int ph = rcParent.bottom - rcParent.top;
    SetWindowPos(hwndDlg, NULL, rcParent.left + (pw - width) / 2, rcParent.top + (ph - height) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

    InvalidateRect(hwndDlg, NULL, TRUE);

    MSG msg;
    while (IsWindow(hwndDlg) && GetMessageW(&msg, NULL, 0, 0))
    {
        if (!IsWindow(hwndDlg)) break;
        if (!IsDialogMessageW(hwndDlg, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    EnableWindow(hwndParent, TRUE);
    SetForegroundWindow(hwndParent);

    int res = g_actionSelectResult;
    g_actionSelectResult = IDCANCEL;
    return res;
}

static char* g_textDialogOut = NULL;
static size_t g_textDialogMax = 0;
static BOOL g_textDialogOk = FALSE;

static LRESULT CALLBACK TextDialogWndProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
        case WM_ERASEBKGND:
        {
            HDC hdc = (HDC)wParam;
            RECT rc; GetClientRect(hwndDlg, &rc);
            HBRUSH hbr = CreateSolidBrush(bgColor);
            FillRect(hdc, &rc, hbr);
            DeleteObject(hbr);
            return 1;
        }
        case WM_CREATE:
        {
            HFONT labelFont = g_hFontControls ? g_hFontControls : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
            HFONT editFont = g_hFontControls;
            HWND lbl = CreateWindowW(L"STATIC", L"Digite o texto que será digitado:",
                       WS_CHILD | WS_VISIBLE | SS_LEFT, 12, 10, 560, 18, hwndDlg, NULL, NULL, NULL);
            SetCtrlFontIf(lbl, labelFont);
            HWND hEdit = CreateWindowW(L"EDIT", L"",
                         WS_CHILD | WS_VISIBLE | WS_BORDER | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL,
                         12, 34, 560, 160, hwndDlg, (HMENU)ID_EDIT_TEXT, NULL, NULL);
            SetCtrlFontIf(hEdit, editFont);
            SendMessageW(hEdit, EM_SETLIMITTEXT, (WPARAM)(g_textDialogMax > 0 ? (g_textDialogMax - 1) : 511), 0);
            HWND ok = CreateWindowW(L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                      200, 204, 88, 32, hwndDlg, (HMENU)ID_OK_TEXT, NULL, NULL);
            HWND cancel = CreateWindowW(L"BUTTON", L"Cancelar", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                          300, 204, 100, 32, hwndDlg, (HMENU)ID_CANCEL_TEXT, NULL, NULL);
            SetCtrlFontIf(ok, editFont);
            SetCtrlFontIf(cancel, editFont);
            return 0;
        }
        case WM_COMMAND:
        {
            int id = LOWORD(wParam);
            if (id == ID_OK_TEXT)
            {
                HWND hEdit = GetDlgItem(hwndDlg, ID_EDIT_TEXT);
                if (hEdit && g_textDialogOut && g_textDialogMax > 0)
                {
                    int wlen = GetWindowTextLengthW(hEdit);
                    if (wlen < 0) wlen = 0;

                    wchar_t* wbuf = (wchar_t*)malloc((size_t)(wlen + 1) * sizeof(wchar_t));
                    if (wbuf)
                    {
                        GetWindowTextW(hEdit, wbuf, wlen + 1);

                        int maxNorm = wlen * 2 + 1;
                        wchar_t* wnorm = (wchar_t*)malloc((size_t)maxNorm * sizeof(wchar_t));
                        if (wnorm)
                        {
                            int ri = 0;
                            int wi = 0;
                            while (wbuf[ri] != L'\0' && wi < maxNorm - 1)
                            {
                                if (wbuf[ri] == L'\r')
                                {
                                    if (wbuf[ri + 1] == L'\n')
                                    {
                                        wnorm[wi++] = L'\r';
                                        wnorm[wi++] = L'\n';
                                        ri += 2;
                                    }
                                    else
                                    {
                                        wnorm[wi++] = L'\r';
                                        ri++;
                                    }
                                }
                                else if (wbuf[ri] == L'\n')
                                {
                                    wnorm[wi++] = L'\r';
                                    wnorm[wi++] = L'\n';
                                    ri++;
                                }
                                else
                                {
                                    wnorm[wi++] = wbuf[ri++];
                                }
                            }
                            wnorm[wi] = L'\0';

                            int bytes_needed = WideCharToMultiByte(CP_ACP, 0, wnorm, -1, NULL, 0, NULL, NULL);
                            if (bytes_needed > 0)
                            {
                                int to_copy = bytes_needed;
                                if ((size_t)to_copy > g_textDialogMax) to_copy = (int)g_textDialogMax;
                                int copied = WideCharToMultiByte(CP_ACP, 0, wnorm, -1, g_textDialogOut, to_copy, NULL, NULL);
                                if (copied == 0)
                                {
                                    g_textDialogOut[0] = '\0';
                                }
                                else if (copied == to_copy && to_copy == (int)g_textDialogMax)
                                {
                                    g_textDialogOut[g_textDialogMax - 1] = '\0';
                                }
                            }
                            else
                            {
                                g_textDialogOut[0] = '\0';
                            }

                            free(wnorm);
                        }
                        else
                        {
                            int bytes_needed = WideCharToMultiByte(CP_ACP, 0, wbuf, -1, NULL, 0, NULL, NULL);
                            if (bytes_needed > 0)
                            {
                                int to_copy = bytes_needed;
                                if ((size_t)to_copy > g_textDialogMax) to_copy = (int)g_textDialogMax;
                                int copied = WideCharToMultiByte(CP_ACP, 0, wbuf, -1, g_textDialogOut, to_copy, NULL, NULL);
                                if (copied == 0)
                                {
                                    g_textDialogOut[0] = '\0';
                                }
                                else if (copied == to_copy && to_copy == (int)g_textDialogMax)
                                {
                                    g_textDialogOut[g_textDialogMax - 1] = '\0';
                                }
                            }
                            else
                            {
                                g_textDialogOut[0] = '\0';
                            }
                        }

                        free(wbuf);
                    }
                    else
                    {
                        g_textDialogOut[0] = '\0';
                    }
                }
                g_textDialogOk = TRUE;
                DestroyWindow(hwndDlg);
                return 0;
            }
            else if (id == ID_CANCEL_TEXT)
            {
                g_textDialogOk = FALSE;
                DestroyWindow(hwndDlg);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
        {
            g_textDialogOk = FALSE;
            DestroyWindow(hwndDlg);
            return 0;
        }
    }
    return DefWindowProcW(hwndDlg, uMsg, wParam, lParam);
}

static BOOL ShowTextInputDialog(HWND hwndParent, char* out, size_t maxLen)
{
    if (!out || maxLen == 0) return FALSE;
    out[0] = '\0';
    g_textDialogOut = out;
    g_textDialogMax = maxLen;
    g_textDialogOk = FALSE;

    const wchar_t CLASS_NAME[] = L"TCC_TextInput_Class_styled2";
    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = TextDialogWndProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassExW(&wc);

    EnableWindow(hwndParent, FALSE);

    int width = 600, height = 280;
    HWND hwndDlg = CreateWindowExW(WS_EX_DLGMODALFRAME,
                   CLASS_NAME,
                   L"Texto da Automação",
                   WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                   CW_USEDEFAULT, CW_USEDEFAULT, width, height,
                   hwndParent, NULL, GetModuleHandle(NULL), NULL);
    if (!hwndDlg)
    {
        EnableWindow(hwndParent, TRUE);
        g_textDialogOut = NULL;
        g_textDialogMax = 0;
        return FALSE;
    }

    RECT rcParent;
    GetWindowRect(hwndParent, &rcParent);
    int pw = rcParent.right - rcParent.left;
    int ph = rcParent.bottom - rcParent.top;
    SetWindowPos(hwndDlg, NULL, rcParent.left + (pw - width) / 2, rcParent.top + (ph - height) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

    InvalidateRect(hwndDlg, NULL, TRUE);
    ShowWindow(hwndDlg, SW_SHOW);
    UpdateWindow(hwndDlg);

    HWND hEdit = GetDlgItem(hwndDlg, ID_EDIT_TEXT);
    if (hEdit)
    {
        SetFocus(hEdit);
        SendMessageW(hEdit, EM_SETSEL, 0, -1);
    }

    MSG msg;
    while (IsWindow(hwndDlg) && GetMessageW(&msg, NULL, 0, 0))
    {
        if (!IsWindow(hwndDlg)) break;
        if (!IsDialogMessageW(hwndDlg, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    EnableWindow(hwndParent, TRUE);
    SetForegroundWindow(hwndParent);

    BOOL ok = g_textDialogOk && out[0] != '\0';

    g_textDialogOut = NULL;
    g_textDialogMax = 0;
    g_textDialogOk = FALSE;

    return ok;
}

static LRESULT CALLBACK DelayDialogWndProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
        case WM_ERASEBKGND:
        {
            HDC hdc = (HDC)wParam;
            RECT rc; GetClientRect(hwndDlg, &rc);
            HBRUSH hbr = CreateSolidBrush(bgColor);
            FillRect(hdc, &rc, hbr);
            DeleteObject(hbr);
            return 1;
        }
        case WM_CREATE:
        {
            HFONT labelFont = g_hFontControls ? g_hFontControls : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
            HFONT editFont = g_hFontControls;
            HWND lbl = CreateWindowW(L"STATIC", L"Tempo de atraso (ms):", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                     12, 10, 320, 18, hwndDlg, NULL, NULL, NULL);
            SetCtrlFontIf(lbl, labelFont);
            HWND hEdit = CreateWindowW(L"EDIT", L"800",
                         WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER | ES_LEFT,
                         12, 34, 140, 28, hwndDlg, (HMENU)ID_EDIT_DELAY, NULL, NULL);
            SetCtrlFontIf(hEdit, editFont);
            HWND ok = CreateWindowW(L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                      170, 34, 88, 32, hwndDlg, (HMENU)ID_OK_DELAY, NULL, NULL);
            HWND cancel = CreateWindowW(L"BUTTON", L"Cancelar", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                          270, 34, 88, 32, hwndDlg, (HMENU)ID_CANCEL_DELAY, NULL, NULL);
            SetCtrlFontIf(ok, editFont);
            SetCtrlFontIf(cancel, editFont);
            return 0;
        }
        case WM_COMMAND:
        {
            int id = LOWORD(wParam);
            if (id == ID_OK_DELAY)
            {
                HWND hEdit = GetDlgItem(hwndDlg, ID_EDIT_DELAY);
                wchar_t buf[32] = {0};
                if (hEdit)
                {
                    GetWindowTextW(hEdit, buf, (int)ARRAYSIZE(buf));
                    int val = _wtoi(buf);
                    if (val <= 0) val = 800;
                    g_delayDialogResult = val;
                }
                else
                {
                    g_delayDialogResult = 800;
                }
                DestroyWindow(hwndDlg);
                return 0;
            }
            else if (id == ID_CANCEL_DELAY)
            {
                DestroyWindow(hwndDlg);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
        {
            DestroyWindow(hwndDlg);
            return 0;
        }
    }
    return DefWindowProcW(hwndDlg, uMsg, wParam, lParam);
}

static int ShowDelayDialog(HWND hwndParent)
{
    const wchar_t CLASS_NAME[] = L"TCC_Delay_Class_styled2";
    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DelayDialogWndProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassExW(&wc);

    g_delayDialogResult = 800;

    EnableWindow(hwndParent, FALSE);

    int width = 380, height = 120;
    HWND hwndDlg = CreateWindowExW(WS_EX_DLGMODALFRAME,
                   CLASS_NAME,
                   L"Configurar Atraso",
                   WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                   CW_USEDEFAULT, CW_USEDEFAULT, width, height,
                   hwndParent, NULL, GetModuleHandle(NULL), NULL);
    if (!hwndDlg)
    {
        EnableWindow(hwndParent, TRUE);
        return g_delayDialogResult;
    }

    RECT rcParent; GetWindowRect(hwndParent, &rcParent);
    int pw = rcParent.right - rcParent.left;
    int ph = rcParent.bottom - rcParent.top;
    SetWindowPos(hwndDlg, NULL, rcParent.left + (pw - width) / 2, rcParent.top + (ph - height) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

    InvalidateRect(hwndDlg, NULL, TRUE);
    ShowWindow(hwndDlg, SW_SHOW);
    UpdateWindow(hwndDlg);

    MSG msg;
    while (IsWindow(hwndDlg) && GetMessageW(&msg, NULL, 0, 0))
    {
        if (!IsWindow(hwndDlg)) break;
        if (!IsDialogMessageW(hwndDlg, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    EnableWindow(hwndParent, TRUE);
    SetForegroundWindow(hwndParent);

    return g_delayDialogResult;
}

static LRESULT CALLBACK RepeatDialogWndProc(HWND hwndDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
        case WM_ERASEBKGND:
        {
            HDC hdc = (HDC)wParam;
            RECT rc; GetClientRect(hwndDlg, &rc);
            HBRUSH hbr = CreateSolidBrush(bgColor);
            FillRect(hdc, &rc, hbr);
            DeleteObject(hbr);
            return 1;
        }
        case WM_CREATE:
        {
            HFONT labelFont = g_hFontControls ? g_hFontControls : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
            HFONT editFont = g_hFontControls;
            HWND lbl = CreateWindowW(L"STATIC", L"Quantas vezes executar a automação?", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                     12, 10, 320, 18, hwndDlg, NULL, NULL, NULL);
            SetCtrlFontIf(lbl, labelFont);
            HWND hEdit = CreateWindowW(L"EDIT", L"1",
                         WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER | ES_LEFT,
                         12, 34, 140, 28, hwndDlg, (HMENU)ID_EDIT_REPEAT, NULL, NULL);
            SetCtrlFontIf(hEdit, editFont);
            HWND ok = CreateWindowW(L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                      170, 34, 88, 32, hwndDlg, (HMENU)ID_OK_REPEAT, NULL, NULL);
            HWND cancel = CreateWindowW(L"BUTTON", L"Cancelar", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                          270, 34, 88, 32, hwndDlg, (HMENU)ID_CANCEL_REPEAT, NULL, NULL);
            SetCtrlFontIf(ok, editFont);
            SetCtrlFontIf(cancel, editFont);
            return 0;
        }
        case WM_COMMAND:
        {
            int id = LOWORD(wParam);
            if (id == ID_OK_REPEAT)
            {
                HWND hEdit = GetDlgItem(hwndDlg, ID_EDIT_REPEAT);
                wchar_t buf[32] = {0};
                if (hEdit)
                {
                    GetWindowTextW(hEdit, buf, (int)ARRAYSIZE(buf));
                    int val = _wtoi(buf);
                    if (val <= 0) val = 1;
                    g_repeatDialogResult = val;
                }
                else
                {
                    g_repeatDialogResult = 1;
                }
                DestroyWindow(hwndDlg);
                return 0;
            }
            else if (id == ID_CANCEL_REPEAT)
            {
                g_repeatDialogResult = 0;
                DestroyWindow(hwndDlg);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
        {
            g_repeatDialogResult = 0;
            DestroyWindow(hwndDlg);
            return 0;
        }
    }
    return DefWindowProcW(hwndDlg, uMsg, wParam, lParam);
}

static int ShowRepeatDialog(HWND hwndParent)
{
    const wchar_t CLASS_NAME[] = L"TCC_Repeat_Class";
    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = RepeatDialogWndProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassExW(&wc);

    g_repeatDialogResult = 1;

    EnableWindow(hwndParent, FALSE);

    int width = 380, height = 120;
    HWND hwndDlg = CreateWindowExW(WS_EX_DLGMODALFRAME,
                   CLASS_NAME,
                   L"Repetições",
                   WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                   CW_USEDEFAULT, CW_USEDEFAULT, width, height,
                   hwndParent, NULL, GetModuleHandle(NULL), NULL);
    if (!hwndDlg)
    {
        EnableWindow(hwndParent, TRUE);
        return 0;
    }

    RECT rcParent; GetWindowRect(hwndParent, &rcParent);
    int pw = rcParent.right - rcParent.left;
    int ph = rcParent.bottom - rcParent.top;
    SetWindowPos(hwndDlg, NULL, rcParent.left + (pw - width) / 2, rcParent.top + (ph - height) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

    InvalidateRect(hwndDlg, NULL, TRUE);
    ShowWindow(hwndDlg, SW_SHOW);
    UpdateWindow(hwndDlg);

    MSG msg;
    while (IsWindow(hwndDlg) && GetMessageW(&msg, NULL, 0, 0))
    {
        if (!IsWindow(hwndDlg)) break;
        if (!IsDialogMessageW(hwndDlg, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    EnableWindow(hwndParent, TRUE);
    SetForegroundWindow(hwndParent);

    return g_repeatDialogResult;
}

static void OpenAddActionDialog(HWND hwnd)
{
    int sel = ShowActionSelectDialog(hwnd);
    if (sel == ID_SEL_MOUSE)
    {
        MessageBoxW(hwnd, L"Após clicar OK, clique na tela onde deseja registrar o clique.", L"Capturar Posição", MB_OK);
        capturing = TRUE;
        hMouseHook = SetWindowsHookEx(WH_MOUSE_LL, MouseHookProc, NULL, 0);
        if (!hMouseHook)
        {
            capturing = FALSE;
            MessageBoxW(hwnd, L"Erro ao iniciar captura de clique.", L"Erro", MB_OK | MB_ICONERROR);
        }
    }
    else if (sel == ID_SEL_KEYBOARD)
    {
        char input[512] = {0};
        if (ShowTextInputDialog(hwnd, input, sizeof(input)))
        {
            size_t len = strlen(input);
            size_t start = 0;
            while (start < len && (input[start] == ' ' || input[start] == '\t' || input[start] == '\n' || input[start] == '\r')) start++;
            size_t end = len;
            while (end > start && (input[end-1] == ' ' || input[end-1] == '\t' || input[end-1] == '\n' || input[end-1] == '\r')) end--;
            if (end <= start)
            {
                MessageBoxW(hwnd, L"Nenhum texto válido informado.", L"Cancelado", MB_OK | MB_ICONINFORMATION);
                return;
            }
            if (start > 0)
            {
                size_t i;
                for (i = 0; i < end - start; i++) input[i] = input[start + i];
                input[i] = '\0';
            }
            else
            {
                input[end] = '\0';
            }

            int delay = ShowDelayDialog(hwnd);
            ActionItem item = {0};
            item.type = ACTION_TYPE;
            strncpy(item.text, input, sizeof(item.text) - 1);
            item.delay = delay;
            AddAction(item);
            RefreshActionList(hwnd);
        }
    }
    else
    {
    }
}

static void MoveSelectedUp(HWND hwnd)
{
    HWND hList = g_hList;
    if (!hList) hList = GetDlgItem(hwnd, ID_LIST_ACTIONS);
    int sel = (int)SendMessageW(hList, LB_GETCURSEL, 0, 0);
    if (sel == LB_ERR)
    {
        MessageBoxW(hwnd, L"Selecione uma ação primeiro.", L"Aviso", MB_OK | MB_ICONEXCLAMATION);
        return;
    }
    if (sel <= 0)
    {
        MessageBoxW(hwnd, L"A ação já está no topo.", L"Aviso", MB_OK | MB_ICONINFORMATION);
        return;
    }
    MoveAction(sel, sel - 1);
    RefreshActionList(hwnd);
    SendMessageW(hList, LB_SETCURSEL, sel - 1, 0);
}

static void MoveSelectedDown(HWND hwnd)
{
    HWND hList = g_hList;
    if (!hList) hList = GetDlgItem(hwnd, ID_LIST_ACTIONS);
    int sel = (int)SendMessageW(hList, LB_GETCURSEL, 0, 0);
    int count = GetActionCount();
    if (sel == LB_ERR)
    {
        MessageBoxW(hwnd, L"Selecione uma ação primeiro.", L"Aviso", MB_OK | MB_ICONEXCLAMATION);
        return;
    }
    if (sel >= count - 1)
    {
        MessageBoxW(hwnd, L"A ação já está embaixo.", L"Aviso", MB_OK | MB_ICONINFORMATION);
        return;
    }
    MoveAction(sel, sel + 1);
    RefreshActionList(hwnd);
    SendMessageW(hList, LB_SETCURSEL, sel + 1, 0);
}

static LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
        case WM_ERASEBKGND:
        {
            HDC hdc = (HDC)wParam;
            RECT rc;
            GetClientRect(hwnd, &rc);
            HBRUSH hbr = CreateSolidBrush(bgColor);
            FillRect(hdc, &rc, hbr);
            DeleteObject(hbr);
            return 1;
        }

        case WM_CREATE:
        {
            g_hwndMain = hwnd;
            bgColor = RGB(247, 247, 249);
            g_hFontHeader = CreateFontW(-22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, VARIABLE_PITCH | FF_SWISS, L"Segoe UI");
            g_hFontControls = CreateFontW(-13, 0, 0, 0, FW_REGULAR, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, VARIABLE_PITCH | FF_SWISS, L"Segoe UI");
            g_hHeader = CreateWindowW(L"STATIC", L"Ferramenta de Automação",
                        WS_CHILD | WS_VISIBLE | SS_LEFT,
                        20, 12, 600, 28, hwnd, NULL, NULL, NULL);
            SetCtrlFontIf(g_hHeader, g_hFontHeader);
            g_hList = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", NULL,
                      WS_CHILD | WS_VISIBLE | LBS_NOTIFY | WS_VSCROLL | LBS_NOINTEGRALHEIGHT,
                      20, 56, 560, 260, hwnd, (HMENU)ID_LIST_ACTIONS, NULL, NULL);
            SetCtrlFontIf(g_hList, g_hFontControls);
            g_hGroup = CreateWindowW(L"BUTTON", L"Controles",
                       WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                       20, 330, 560, 140, hwnd, NULL, NULL, NULL);
            SetCtrlFontIf(g_hGroup, g_hFontControls);
            g_btnAdd = CreateWindowW(L"BUTTON", L"Adicionar",
                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_CENTER,
                       0,0,0,0, hwnd, (HMENU)ID_BTN_ADD_ACTION, NULL, NULL);
            g_btnDelete = CreateWindowW(L"BUTTON", L"Excluir",
                          WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_CENTER,
                          0,0,0,0, hwnd, (HMENU)ID_BTN_DELETE_ACTION, NULL, NULL);
            g_btnRun = CreateWindowW(L"BUTTON", L"Executar",
                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_CENTER,
                       0,0,0,0, hwnd, (HMENU)ID_BTN_RUN_ACTIONS, NULL, NULL);
            g_btnUp = CreateWindowW(L"BUTTON", L"Subir",
                      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_CENTER,
                      0,0,0,0, hwnd, (HMENU)ID_BTN_MOVE_UP, NULL, NULL);
            g_btnDown = CreateWindowW(L"BUTTON", L"Descer",
                        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_CENTER,
                        0,0,0,0, hwnd, (HMENU)ID_BTN_MOVE_DOWN, NULL, NULL);
            HWND buttons[] = { g_btnAdd, g_btnDelete, g_btnRun, g_btnUp, g_btnDown };
            for (int i = 0; i < (int)(sizeof(buttons)/sizeof(buttons[0])); ++i)
            {
                SetCtrlFontIf(buttons[i], g_hFontControls);
            }
            SetWindowPos(hwnd, NULL, 0,0, 620, 520, SWP_NOMOVE | SWP_NOZORDER);
            SendMessageW(hwnd, WM_SIZE, 0, 0);
            RefreshActionList(hwnd);
            return 0;
        }

        case WM_SIZE:
        {
            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            const int margin = 20;
            const int gap = 12;
            int header_h = 40;
            int list_x = margin;
            int list_y = margin + header_h;
            int list_w = w - margin * 2;
            int group_h = 160;
            int list_h = h - margin - header_h - group_h - gap;
            if (list_h < 120) list_h = 120;
            if (g_hHeader) SetWindowPos(g_hHeader, NULL, list_x, margin/2, list_w, header_h, SWP_NOZORDER);
            if (g_hList) SetWindowPos(g_hList, NULL, list_x, list_y, list_w, list_h, SWP_NOZORDER);
            if (g_hGroup) SetWindowPos(g_hGroup, NULL, list_x, list_y + list_h + gap, list_w, group_h - 20, SWP_NOZORDER);
            int gb_x = list_x + 12;
            int gb_y = list_y + list_h + gap + 16;
            int gb_w = list_w - 24;
            int row1_y = gb_y + 6;
            int row1_h = 44;
            int spacing = 12;
            int btn1_w = (gb_w - (spacing*2)) / 3;
            int b1x = gb_x;
            int b2x = gb_x + btn1_w + spacing;
            int b3x = gb_x + (btn1_w + spacing) * 2;
            if (g_btnAdd)    SetWindowPos(g_btnAdd, NULL, b1x, row1_y, btn1_w, row1_h, SWP_NOZORDER);
            if (g_btnDelete) SetWindowPos(g_btnDelete, NULL, b2x, row1_y, btn1_w, row1_h, SWP_NOZORDER);
            if (g_btnRun)    SetWindowPos(g_btnRun, NULL, b3x, row1_y, btn1_w, row1_h, SWP_NOZORDER);
            int row2_y = row1_y + row1_h + 12;
            int btn2_w = (gb_w - spacing) / 2;
            int b4x = gb_x;
            int b5x = gb_x + btn2_w + spacing;
            if (g_btnUp)   SetWindowPos(g_btnUp, NULL, b4x, row2_y, btn2_w, row1_h, SWP_NOZORDER);
            if (g_btnDown) SetWindowPos(g_btnDown, NULL, b5x, row2_y, btn2_w, row1_h, SWP_NOZORDER);
            return 0;
        }

        case WM_APP_CAPTURED:
        {
            int delay = ShowDelayDialog(hwnd);
            ActionItem item = {0};
            item.type = ACTION_CLICK;
            item.x = (int)wParam;
            item.y = (int)lParam;
            item.delay = delay;
            AddAction(item);
            RefreshActionList(hwnd);
            return 0;
        }

        case WM_APP_DONE:
        {
            MessageBoxW(hwnd, L"Automação concluída com sucesso!", L"Sucesso", MB_OK);
            return 0;
        }

        case WM_COMMAND:
        {
            switch (LOWORD(wParam))
            {
                case ID_BTN_ADD_ACTION:
                    OpenAddActionDialog(hwnd);
                    break;

                case ID_BTN_DELETE_ACTION:
                {
                    HWND hList = g_hList;
                    if (!hList) hList = GetDlgItem(hwnd, ID_LIST_ACTIONS);
                    int selidx = (int)SendMessageW(hList, LB_GETCURSEL, 0, 0);
                    if (selidx != LB_ERR)
                    {
                        DeleteAction(selidx);
                        RefreshActionList(hwnd);
                    }
                    else
                    {
                        MessageBoxW(hwnd, L"Nenhuma ação selecionada.", L"Aviso", MB_OK | MB_ICONEXCLAMATION);
                    }
                    break;
                }

                case ID_BTN_RUN_ACTIONS:
                    if (GetActionCount() == 0)
                    {
                        MessageBoxW(hwnd, L"Nenhuma ação registrada!", L"Aviso", MB_OK | MB_ICONEXCLAMATION);
                    }
                    else
                    {
                        int repeats = ShowRepeatDialog(hwnd);
                        if (repeats <= 0)
                        {
                            break;
                        }
                        RunParams* rp = (RunParams*)malloc(sizeof(RunParams));
                        if (!rp)
                        {
                            MessageBoxW(hwnd, L"Erro ao iniciar thread.", L"Erro", MB_OK | MB_ICONERROR);
                            break;
                        }
                        rp->hwnd = hwnd;
                        rp->repeats = repeats;
                        HANDLE hThread = CreateThread(NULL, 0, RunAutomationThread, rp, 0, NULL);
                        if (!hThread)
                        {
                            free(rp);
                            MessageBoxW(hwnd, L"Erro ao criar thread de execução.", L"Erro", MB_OK | MB_ICONERROR);
                        }
                        else
                        {
                            CloseHandle(hThread);
                        }
                    }
                    break;

                case ID_BTN_MOVE_UP:
                    MoveSelectedUp(hwnd);
                    break;
                case ID_BTN_MOVE_DOWN:
                    MoveSelectedDown(hwnd);
                    break;
            }
            return 0;
        }

        case WM_DESTROY:
        {
            if (hMouseHook) UnhookWindowsHookEx(hMouseHook);
            if (g_hFontHeader) { DeleteObject(g_hFontHeader); g_hFontHeader = NULL; }
            if (g_hFontControls) { DeleteObject(g_hFontControls); g_hFontControls = NULL; }
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, PWSTR cmd, int nCmdShow)
{
    const wchar_t CLASS_NAME[] = L"AutomationApp";
    WNDCLASSEXW wc = {0};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInst;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0, CLASS_NAME, L"Projeto TCC - Automação Desktop",
                WS_OVERLAPPEDWINDOW ^ WS_THICKFRAME ^ WS_MAXIMIZEBOX,
                CW_USEDEFAULT, CW_USEDEFAULT, 620, 520,
                NULL, NULL, hInst, NULL);

    if (!hwnd) return 1;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return (int)msg.wParam;
}
