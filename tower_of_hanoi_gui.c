#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>

#define MIN_DISKS 3
#define MAX_DISKS 8
#define NUM_PEGS 3
#define MAX_HISTORY 512
#define MAX_SOLVE_STEPS 512

#define ID_BTN_MINUS 101
#define ID_BTN_PLUS  102
#define ID_BTN_UNDO  103
#define ID_BTN_RESET 104
#define ID_BTN_SOLVE 105
#define TIMER_SOLVE  1

typedef struct {
    int items[MAX_DISKS];
    int top;
} Stack;

typedef struct {
    int from;
    int to;
    int disk;
} MoveRecord;

typedef struct {
    Stack pegs[NUM_PEGS];
    MoveRecord history[MAX_HISTORY];
    int historyTop;
    int diskCount;
    int moveCount;
    int selectedPeg; /* -1 when none selected */
    int isSolving;
    MoveRecord solveQueue[MAX_SOLVE_STEPS];
    int solveLen;
    int solveIdx;
    char statusText[160];
    COLORREF statusColor;
} GameState;

static GameState g_game;
static HWND g_hwndMain = NULL;
static HWND g_btnMinus, g_btnPlus, g_btnUndo, g_btnReset, g_btnSolve;

static const COLORREF DISK_COLORS[MAX_DISKS] = {
    RGB(56, 189, 248),   /* Sky */
    RGB(52, 211, 153),   /* Emerald */
    RGB(167, 139, 250),  /* Violet */
    RGB(251, 191, 36),   /* Amber */
    RGB(251, 113, 133),  /* Rose */
    RGB(249, 115, 22),   /* Orange */
    RGB(45, 212, 191),   /* Teal */
    RGB(232, 121, 249)   /* Fuchsia */
};

/* Stack operations */
static void stackInit(Stack *s) { s->top = -1; }
static int stackIsEmpty(const Stack *s) { return s->top < 0; }
static int stackSize(const Stack *s) { return s->top + 1; }
static int stackPeek(const Stack *s) { return stackIsEmpty(s) ? -1 : s->items[s->top]; }

static void stackPush(Stack *s, int val) {
    if (s->top < MAX_DISKS - 1) s->items[++(s->top)] = val;
}

static int stackPop(Stack *s) {
    return stackIsEmpty(s) ? -1 : s->items[(s->top)--];
}

static int optimalMoves(int n) {
    return (1 << n) - 1;
}

static int isSolved(void) {
    return stackSize(&g_game.pegs[2]) == g_game.diskCount;
}

static void setStatus(const char *msg, COLORREF color) {
    snprintf(g_game.statusText, sizeof(g_game.statusText), "%s", msg);
    g_game.statusColor = color;
}

static void updateButtons(void) {
    if (!g_hwndMain) return;
    EnableWindow(g_btnMinus, !g_game.isSolving && g_game.diskCount > MIN_DISKS);
    EnableWindow(g_btnPlus, !g_game.isSolving && g_game.diskCount < MAX_DISKS);
    EnableWindow(g_btnUndo, !g_game.isSolving && g_game.historyTop >= 0);
    SetWindowTextA(g_btnSolve, g_game.isSolving ? "Stop Solve" : "Auto Solve");
}

static void stopSolving(void) {
    if (g_game.isSolving) {
        KillTimer(g_hwndMain, TIMER_SOLVE);
        g_game.isSolving = 0;
        g_game.solveLen = 0;
        g_game.solveIdx = 0;
        updateButtons();
    }
}

static void initGame(int diskCount) {
    stopSolving();
    g_game.diskCount = diskCount;
    g_game.moveCount = 0;
    g_game.historyTop = -1;
    g_game.selectedPeg = -1;

    for (int i = 0; i < NUM_PEGS; i++) {
        stackInit(&g_game.pegs[i]);
    }
    for (int size = diskCount; size >= 1; size--) {
        stackPush(&g_game.pegs[0], size);
    }

    setStatus("Click a peg (or press 1, 2, 3) to pick up and place disks.", RGB(148, 163, 184));
    updateButtons();
    if (g_hwndMain) InvalidateRect(g_hwndMain, NULL, FALSE);
}

static int canMove(int fromPeg, int toPeg) {
    if (fromPeg < 0 || fromPeg >= NUM_PEGS || toPeg < 0 || toPeg >= NUM_PEGS) return 0;
    if (fromPeg == toPeg) return 0;
    if (stackIsEmpty(&g_game.pegs[fromPeg])) return 0;
    if (stackIsEmpty(&g_game.pegs[toPeg])) return 1;
    return stackPeek(&g_game.pegs[fromPeg]) < stackPeek(&g_game.pegs[toPeg]);
}

static int executeMove(int fromPeg, int toPeg) {
    if (!canMove(fromPeg, toPeg)) return 0;

    int disk = stackPop(&g_game.pegs[fromPeg]);
    stackPush(&g_game.pegs[toPeg], disk);
    g_game.moveCount++;
    g_game.selectedPeg = -1;

    if (g_game.historyTop < MAX_HISTORY - 1) {
        g_game.history[++(g_game.historyTop)] = (MoveRecord){fromPeg, toPeg, disk};
    }

    if (isSolved()) {
        int opt = optimalMoves(g_game.diskCount);
        char msg[160];
        snprintf(msg, sizeof(msg), "Solved %d disks in %d moves! (Optimal: %d)",
                 g_game.diskCount, g_game.moveCount, opt);
        setStatus(msg, RGB(74, 222, 128));
        if (g_game.isSolving) {
            stopSolving();
        }
    } else {
        char msg[160];
        snprintf(msg, sizeof(msg), "Moved Disk %d from Peg %c to Peg %c.",
                 disk, 'A' + fromPeg, 'A' + toPeg);
        setStatus(msg, RGB(148, 163, 184));
    }

    updateButtons();
    InvalidateRect(g_hwndMain, NULL, FALSE);
    return 1;
}

static void undoMove(void) {
    if (g_game.isSolving || g_game.historyTop < 0) return;
    MoveRecord last = g_game.history[(g_game.historyTop)--];
    int disk = stackPop(&g_game.pegs[last.to]);
    stackPush(&g_game.pegs[last.from], disk);
    if (g_game.moveCount > 0) g_game.moveCount--;
    g_game.selectedPeg = -1;

    char msg[160];
    snprintf(msg, sizeof(msg), "Undid move: Disk %d returned to Peg %c.", disk, 'A' + last.from);
    setStatus(msg, RGB(148, 163, 184));
    updateButtons();
    InvalidateRect(g_hwndMain, NULL, FALSE);
}

static void handlePegInteraction(int pegIndex) {
    if (g_game.isSolving || isSolved()) return;

    if (g_game.selectedPeg == -1) {
        if (stackIsEmpty(&g_game.pegs[pegIndex])) {
            char msg[160];
            snprintf(msg, sizeof(msg), "Peg %c is empty. Choose a peg with disks.", 'A' + pegIndex);
            setStatus(msg, RGB(248, 113, 113));
            InvalidateRect(g_hwndMain, NULL, FALSE);
            return;
        }
        g_game.selectedPeg = pegIndex;
        char msg[160];
        snprintf(msg, sizeof(msg), "Selected Disk %d on Peg %c. Click destination peg.",
                 stackPeek(&g_game.pegs[pegIndex]), 'A' + pegIndex);
        setStatus(msg, RGB(56, 189, 248));
        InvalidateRect(g_hwndMain, NULL, FALSE);
        return;
    }

    if (g_game.selectedPeg == pegIndex) {
        g_game.selectedPeg = -1;
        setStatus("Selection cleared.", RGB(148, 163, 184));
        InvalidateRect(g_hwndMain, NULL, FALSE);
        return;
    }

    int fromPeg = g_game.selectedPeg;
    if (!executeMove(fromPeg, pegIndex)) {
        g_game.selectedPeg = -1;
        char msg[160];
        snprintf(msg, sizeof(msg), "Invalid move: larger disk cannot go on smaller disk (Peg %c).",
                 'A' + pegIndex);
        setStatus(msg, RGB(248, 113, 113));
        InvalidateRect(g_hwndMain, NULL, FALSE);
    }
}

/* Recursive auto-solver planner from any valid board state */
static int findDiskPegSim(const Stack sim[NUM_PEGS], int diskSize) {
    for (int p = 0; p < NUM_PEGS; p++) {
        for (int i = 0; i <= sim[p].top; i++) {
            if (sim[p].items[i] == diskSize) return p;
        }
    }
    return -1;
}

static void planRecursive(Stack sim[NUM_PEGS], int diskSize, int targetPeg) {
    if (diskSize < 1 || g_game.solveLen >= MAX_SOLVE_STEPS) return;
    int currentPeg = findDiskPegSim(sim, diskSize);
    if (currentPeg == targetPeg) {
        planRecursive(sim, diskSize - 1, targetPeg);
        return;
    }
    int auxPeg = 3 - currentPeg - targetPeg;
    planRecursive(sim, diskSize - 1, auxPeg);

    stackPop(&sim[currentPeg]);
    stackPush(&sim[targetPeg], diskSize);
    if (g_game.solveLen < MAX_SOLVE_STEPS) {
        g_game.solveQueue[g_game.solveLen++] = (MoveRecord){currentPeg, targetPeg, diskSize};
    }

    planRecursive(sim, diskSize - 1, targetPeg);
}

static void toggleAutoSolve(void) {
    if (g_game.isSolving) {
        stopSolving();
        setStatus("Auto-solve paused. Continue playing or reset.", RGB(148, 163, 184));
        InvalidateRect(g_hwndMain, NULL, FALSE);
        return;
    }

    if (isSolved()) {
        initGame(g_game.diskCount);
    }

    Stack sim[NUM_PEGS];
    for (int i = 0; i < NUM_PEGS; i++) sim[i] = g_game.pegs[i];

    g_game.solveLen = 0;
    g_game.solveIdx = 0;
    planRecursive(sim, g_game.diskCount, 2);

    if (g_game.solveLen == 0) return;

    g_game.isSolving = 1;
    g_game.selectedPeg = -1;
    setStatus("Auto-solving using recursive algorithm...", RGB(56, 189, 248));
    updateButtons();
    InvalidateRect(g_hwndMain, NULL, FALSE);
    SetTimer(g_hwndMain, TIMER_SOLVE, 320, NULL);
}

static void drawBoard(HDC hdc, RECT clientRect) {
    int width = clientRect.right - clientRect.left;
    int height = clientRect.bottom - clientRect.top;

    /* Background */
    HBRUSH bgBrush = CreateSolidBrush(RGB(15, 23, 42));
    FillRect(hdc, &clientRect, bgBrush);
    DeleteObject(bgBrush);

    SetBkMode(hdc, TRANSPARENT);

    HFONT titleFont = CreateFontA(28, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    HFONT uiFont = CreateFontA(18, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    HFONT diskFont = CreateFontA(15, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                 DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                 CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");

    /* Header */
    HFONT oldFont = (HFONT)SelectObject(hdc, titleFont);
    SetTextColor(hdc, RGB(248, 250, 252));
    TextOutA(hdc, 28, 18, "Tower of Hanoi", 14);

    SelectObject(hdc, uiFont);
    char stats[128];
    snprintf(stats, sizeof(stats), "Disks: %d    |    Moves: %d    |    Optimal: %d",
             g_game.diskCount, g_game.moveCount, optimalMoves(g_game.diskCount));
    SetTextColor(hdc, RGB(148, 163, 184));
    TextOutA(hdc, 28, 52, stats, (int)strlen(stats));

    /* Status banner */
    RECT statusRect = {28, 86, width - 28, 120};
    HBRUSH bannerBrush = CreateSolidBrush(RGB(30, 41, 59));
    FillRect(hdc, &statusRect, bannerBrush);
    DeleteObject(bannerBrush);

    RECT accentBar = {28, 86, 33, 120};
    HBRUSH accentBrush = CreateSolidBrush(g_game.statusColor);
    FillRect(hdc, &accentBar, accentBrush);
    DeleteObject(accentBrush);

    SetTextColor(hdc, g_game.statusColor);
    RECT textRect = {44, 92, width - 36, 116};
    DrawTextA(hdc, g_game.statusText, -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* Board area */
    int boardTop = 140;
    int baseY = height - 64;
    int colWidth = (width - 56) / NUM_PEGS;
    int rodTop = boardTop + 30;
    int rodWidth = 12;
    int baseWidth = (int)(colWidth * 0.78);
    int diskHeight = 24;
    int diskGap = 4;

    HBRUSH rodBrush = CreateSolidBrush(RGB(100, 116, 139));
    HBRUSH baseBrush = CreateSolidBrush(RGB(71, 85, 105));
    HBRUSH selBgBrush = CreateSolidBrush(RGB(23, 37, 58));
    HPEN noPen = CreatePen(PS_NULL, 0, 0);
    HPEN selPen = CreatePen(PS_SOLID, 2, RGB(56, 189, 248));
    HPEN diskBorderPen = CreatePen(PS_SOLID, 1, RGB(15, 23, 42));
    HPEN liftedPen = CreatePen(PS_SOLID, 2, RGB(248, 250, 252));

    for (int p = 0; p < NUM_PEGS; p++) {
        int colLeft = 28 + p * colWidth;
        int centerX = colLeft + colWidth / 2;

        /* Highlight selected peg column */
        if (g_game.selectedPeg == p) {
            RECT pegBox = {colLeft + 6, boardTop, colLeft + colWidth - 6, baseY + 42};
            SelectObject(hdc, selBgBrush);
            SelectObject(hdc, selPen);
            RoundRect(hdc, pegBox.left, pegBox.top, pegBox.right, pegBox.bottom, 14, 14);
        }

        /* Peg rod */
        SelectObject(hdc, noPen);
        SelectObject(hdc, rodBrush);
        RoundRect(hdc, centerX - rodWidth / 2, rodTop, centerX + rodWidth / 2, baseY, 6, 6);

        /* Peg base */
        SelectObject(hdc, baseBrush);
        RoundRect(hdc, centerX - baseWidth / 2, baseY, centerX + baseWidth / 2, baseY + 14, 6, 6);

        /* Peg label */
        char label[16];
        snprintf(label, sizeof(label), "Peg %c (%d)", 'A' + p, p + 1);
        SetTextColor(hdc, g_game.selectedPeg == p ? RGB(56, 189, 248) : RGB(148, 163, 184));
        SelectObject(hdc, uiFont);
        RECT lblRect = {colLeft, baseY + 18, colLeft + colWidth, baseY + 44};
        DrawTextA(hdc, label, -1, &lblRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        /* Disks */
        SelectObject(hdc, diskFont);
        int count = stackSize(&g_game.pegs[p]);
        for (int i = 0; i < count; i++) {
            int diskSize = g_game.pegs[p].items[i];
            int minW = 54;
            int maxW = baseWidth - 16;
            int dWidth = (g_game.diskCount == 1)
                             ? maxW
                             : minW + ((diskSize - 1) * (maxW - minW)) / (g_game.diskCount - 1);

            int isTop = (i == count - 1);
            int isLifted = (isTop && g_game.selectedPeg == p);
            int liftOffset = isLifted ? 18 : 0;

            int bottom = baseY - 2 - i * (diskHeight + diskGap) - liftOffset;
            int top = bottom - diskHeight;
            int left = centerX - dWidth / 2;
            int right = centerX + dWidth / 2;

            HBRUSH dBrush = CreateSolidBrush(DISK_COLORS[(diskSize - 1) % MAX_DISKS]);
            SelectObject(hdc, dBrush);
            SelectObject(hdc, isLifted ? liftedPen : diskBorderPen);
            RoundRect(hdc, left, top, right, bottom, 12, 12);
            DeleteObject(dBrush);

            char dNum[8];
            snprintf(dNum, sizeof(dNum), "%d", diskSize);
            SetTextColor(hdc, RGB(15, 23, 42));
            RECT dRect = {left, top, right, bottom};
            DrawTextA(hdc, dNum, -1, &dRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }

    DeleteObject(rodBrush);
    DeleteObject(baseBrush);
    DeleteObject(selBgBrush);
    DeleteObject(noPen);
    DeleteObject(selPen);
    DeleteObject(diskBorderPen);
    DeleteObject(liftedPen);

    SelectObject(hdc, oldFont);
    DeleteObject(titleFont);
    DeleteObject(uiFont);
    DeleteObject(diskFont);
}

static void layoutButtons(int width) {
    int y = 22;
    int btnH = 30;
    int x = width - 28;

    x -= 104;
    MoveWindow(g_btnSolve, x, y, 104, btnH, TRUE);
    x -= 80;
    MoveWindow(g_btnReset, x, y, 72, btnH, TRUE);
    x -= 80;
    MoveWindow(g_btnUndo, x, y, 72, btnH, TRUE);
    x -= 84;
    MoveWindow(g_btnPlus, x, y, 76, btnH, TRUE);
    x -= 84;
    MoveWindow(g_btnMinus, x, y, 76, btnH, TRUE);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            g_hwndMain = hwnd;
            HFONT btnFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

            g_btnMinus = CreateWindowA("BUTTON", "- Disk", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                       0, 0, 76, 30, hwnd, (HMENU)ID_BTN_MINUS, NULL, NULL);
            g_btnPlus = CreateWindowA("BUTTON", "+ Disk", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                      0, 0, 76, 30, hwnd, (HMENU)ID_BTN_PLUS, NULL, NULL);
            g_btnUndo = CreateWindowA("BUTTON", "Undo", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                      0, 0, 72, 30, hwnd, (HMENU)ID_BTN_UNDO, NULL, NULL);
            g_btnReset = CreateWindowA("BUTTON", "Reset", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                       0, 0, 72, 30, hwnd, (HMENU)ID_BTN_RESET, NULL, NULL);
            g_btnSolve = CreateWindowA("BUTTON", "Auto Solve", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                       0, 0, 104, 30, hwnd, (HMENU)ID_BTN_SOLVE, NULL, NULL);

            SendMessage(g_btnMinus, WM_SETFONT, (WPARAM)btnFont, TRUE);
            SendMessage(g_btnPlus, WM_SETFONT, (WPARAM)btnFont, TRUE);
            SendMessage(g_btnUndo, WM_SETFONT, (WPARAM)btnFont, TRUE);
            SendMessage(g_btnReset, WM_SETFONT, (WPARAM)btnFont, TRUE);
            SendMessage(g_btnSolve, WM_SETFONT, (WPARAM)btnFont, TRUE);

            initGame(3);
            return 0;
        }

        case WM_SIZE: {
            int width = LOWORD(lParam);
            layoutButtons(width);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }

        case WM_COMMAND: {
            switch (LOWORD(wParam)) {
                case ID_BTN_MINUS:
                    if (g_game.diskCount > MIN_DISKS) initGame(g_game.diskCount - 1);
                    break;
                case ID_BTN_PLUS:
                    if (g_game.diskCount < MAX_DISKS) initGame(g_game.diskCount + 1);
                    break;
                case ID_BTN_UNDO:
                    undoMove();
                    break;
                case ID_BTN_RESET:
                    initGame(g_game.diskCount);
                    break;
                case ID_BTN_SOLVE:
                    toggleAutoSolve();
                    break;
            }
            SetFocus(hwnd);
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int x = (short)LOWORD(lParam);
            int y = (short)HIWORD(lParam);
            RECT rc;
            GetClientRect(hwnd, &rc);
            if (y >= 130 && x >= 28 && x <= rc.right - 28) {
                int colWidth = (rc.right - rc.left - 56) / NUM_PEGS;
                int peg = (x - 28) / colWidth;
                if (peg >= 0 && peg < NUM_PEGS) {
                    handlePegInteraction(peg);
                }
            }
            return 0;
        }

        case WM_KEYDOWN: {
            if (wParam == '1') handlePegInteraction(0);
            else if (wParam == '2') handlePegInteraction(1);
            else if (wParam == '3') handlePegInteraction(2);
            else if (wParam == 'U') undoMove();
            else if (wParam == 'R') initGame(g_game.diskCount);
            else if (wParam == 'S') toggleAutoSolve();
            return 0;
        }

        case WM_TIMER: {
            if (wParam == TIMER_SOLVE && g_game.isSolving) {
                if (g_game.solveIdx < g_game.solveLen) {
                    MoveRecord mv = g_game.solveQueue[g_game.solveIdx++];
                    executeMove(mv.from, mv.to);
                } else {
                    stopSolving();
                }
            }
            return 0;
        }

        case WM_ERASEBKGND:
            return 1; /* Prevent flicker; double-buffered in WM_PAINT */

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);

            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBmp = CreateCompatibleBitmap(hdc, rc.right - rc.left, rc.bottom - rc.top);
            HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

            drawBoard(memDC, rc);
            BitBlt(hdc, 0, 0, rc.right - rc.left, rc.bottom - rc.top, memDC, 0, 0, SRCCOPY);

            SelectObject(memDC, oldBmp);
            DeleteObject(memBmp);
            DeleteDC(memDC);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DESTROY:
            stopSolving();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)lpCmdLine;

    const char *CLASS_NAME = "TowerOfHanoiWin32";
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);

    if (!RegisterClassA(&wc)) return 1;

    HWND hwnd = CreateWindowExA(
        0, CLASS_NAME, "Tower of Hanoi — C (Win32 GUI)",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 880, 520,
        NULL, NULL, hInstance, NULL
    );
    if (!hwnd) return 1;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    return (int)msg.wParam;
}
