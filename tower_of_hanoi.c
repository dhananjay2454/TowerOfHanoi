#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#define SLEEP_MS(ms) Sleep(ms)
#else
#include <unistd.h>
#define SLEEP_MS(ms) usleep((ms) * 1000)
#endif

#define MIN_DISKS 3
#define MAX_DISKS 8
#define NUM_PEGS 3
#define MAX_HISTORY 512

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
} GameState;

/* Stack operations */
void stackInit(Stack *s) {
    s->top = -1;
}

int stackIsEmpty(const Stack *s) {
    return s->top < 0;
}

int stackSize(const Stack *s) {
    return s->top + 1;
}

int stackPeek(const Stack *s) {
    if (stackIsEmpty(s)) return -1;
    return s->items[s->top];
}

int stackPush(Stack *s, int val) {
    if (s->top >= MAX_DISKS - 1) return 0;
    s->items[++(s->top)] = val;
    return 1;
}

int stackPop(Stack *s) {
    if (stackIsEmpty(s)) return -1;
    return s->items[(s->top)--];
}

/* Game initialization and helpers */
int optimalMoves(int n) {
    return (1 << n) - 1;
}

void initGame(GameState *game, int diskCount) {
    game->diskCount = diskCount;
    game->moveCount = 0;
    game->historyTop = -1;

    for (int i = 0; i < NUM_PEGS; i++) {
        stackInit(&game->pegs[i]);
    }
    for (int size = diskCount; size >= 1; size--) {
        stackPush(&game->pegs[0], size);
    }
}

int isSolved(const GameState *game) {
    return stackSize(&game->pegs[2]) == game->diskCount;
}

int canMove(const GameState *game, int fromPeg, int toPeg) {
    if (fromPeg < 0 || fromPeg >= NUM_PEGS || toPeg < 0 || toPeg >= NUM_PEGS) {
        return 0;
    }
    if (fromPeg == toPeg) return 0;
    if (stackIsEmpty(&game->pegs[fromPeg])) return 0;
    if (stackIsEmpty(&game->pegs[toPeg])) return 1;
    return stackPeek(&game->pegs[fromPeg]) < stackPeek(&game->pegs[toPeg]);
}

int makeMove(GameState *game, int fromPeg, int toPeg, int recordHistory) {
    if (!canMove(game, fromPeg, toPeg)) return 0;

    int disk = stackPop(&game->pegs[fromPeg]);
    stackPush(&game->pegs[toPeg], disk);
    game->moveCount++;

    if (recordHistory && game->historyTop < MAX_HISTORY - 1) {
        game->history[++(game->historyTop)] = (MoveRecord){fromPeg, toPeg, disk};
    }
    return 1;
}

int undoMove(GameState *game) {
    if (game->historyTop < 0) return 0;

    MoveRecord last = game->history[(game->historyTop)--];
    int disk = stackPop(&game->pegs[last.to]);
    stackPush(&game->pegs[last.from], disk);
    if (game->moveCount > 0) game->moveCount--;
    return 1;
}

/* Rendering */
void printDiskRow(int diskSize, int maxDisk) {
    int colWidth = maxDisk * 2 + 3;
    if (diskSize <= 0) {
        int pad = (colWidth - 1) / 2;
        for (int i = 0; i < pad; i++) putchar(' ');
        putchar('|');
        for (int i = 0; i < colWidth - pad - 1; i++) putchar(' ');
        return;
    }

    int diskWidth = diskSize * 2 + 1;
    int pad = (colWidth - diskWidth) / 2;
    for (int i = 0; i < pad; i++) putchar(' ');
    for (int i = 0; i < diskSize; i++) putchar('=');
    printf("%d", diskSize);
    for (int i = 0; i < diskSize; i++) putchar('=');
    for (int i = 0; i < colWidth - pad - diskWidth; i++) putchar(' ');
}

void renderBoard(const GameState *game) {
    int n = game->diskCount;
    int colWidth = n * 2 + 3;

    printf("\n=================================================\n");
    printf("  TOWER OF HANOI (C) | Disks: %d | Moves: %d / %d\n",
           n, game->moveCount, optimalMoves(n));
    printf("=================================================\n\n");

    for (int level = n - 1; level >= 0; level--) {
        printf("  ");
        for (int p = 0; p < NUM_PEGS; p++) {
            int disk = (level <= game->pegs[p].top) ? game->pegs[p].items[level] : 0;
            printDiskRow(disk, n);
            printf("  ");
        }
        putchar('\n');
    }

    /* Base line */
    printf("  ");
    for (int p = 0; p < NUM_PEGS; p++) {
        for (int i = 0; i < colWidth; i++) putchar('-');
        printf("  ");
    }
    putchar('\n');

    /* Peg labels */
    printf("  ");
    const char labels[NUM_PEGS] = {'A', 'B', 'C'};
    for (int p = 0; p < NUM_PEGS; p++) {
        int pad = (colWidth - 5) / 2;
        for (int i = 0; i < pad; i++) putchar(' ');
        printf("Peg %c", labels[p]);
        for (int i = 0; i < colWidth - pad - 5; i++) putchar(' ');
        printf("  ");
    }
    printf("\n\n");
}

/* Recursive solver from any valid board state */
int findDiskPeg(const GameState *game, int diskSize) {
    for (int p = 0; p < NUM_PEGS; p++) {
        for (int i = 0; i <= game->pegs[p].top; i++) {
            if (game->pegs[p].items[i] == diskSize) return p;
        }
    }
    return -1;
}

void solveRecursive(GameState *game, int diskSize, int targetPeg, int delayMs) {
    if (diskSize < 1) return;

    int currentPeg = findDiskPeg(game, diskSize);
    if (currentPeg == targetPeg) {
        solveRecursive(game, diskSize - 1, targetPeg, delayMs);
        return;
    }

    int auxPeg = 3 - currentPeg - targetPeg;
    solveRecursive(game, diskSize - 1, auxPeg, delayMs);

    makeMove(game, currentPeg, targetPeg, 1);
    printf("Auto-Solve: Move Disk %d from Peg %c -> Peg %c\n",
           diskSize, 'A' + currentPeg, 'A' + targetPeg);
    renderBoard(game);
    if (delayMs > 0) SLEEP_MS(delayMs);

    solveRecursive(game, diskSize - 1, targetPeg, delayMs);
}

/* Input parsing */
int parsePegChar(char ch) {
    ch = (char)toupper((unsigned char)ch);
    if (ch == 'A' || ch == '1') return 0;
    if (ch == 'B' || ch == '2') return 1;
    if (ch == 'C' || ch == '3') return 2;
    return -1;
}

int promptDiskCount(void) {
    char buf[64];
    while (1) {
        printf("Enter number of disks (%d-%d) [default 3]: ", MIN_DISKS, MAX_DISKS);
        if (!fgets(buf, sizeof(buf), stdin)) return 3;
        if (buf[0] == '\n' || buf[0] == '\r') return 3;

        char *endptr = NULL;
        long val = strtol(buf, &endptr, 10);
        if (endptr != buf && val >= MIN_DISKS && val <= MAX_DISKS) {
            return (int)val;
        }
        printf("Please enter a valid number between %d and %d.\n", MIN_DISKS, MAX_DISKS);
    }
}

void printHelp(void) {
    printf("Commands:\n");
    printf("  <from> <to>  Move top disk (e.g., 'A C' or '1 3')\n");
    printf("  U            Undo last move\n");
    printf("  S            Auto-solve from current state (recursive)\n");
    printf("  R            Reset / change disk count\n");
    printf("  Q            Quit\n\n");
}

int main(void) {
    GameState game;
    int disks = promptDiskCount();
    initGame(&game, disks);

    char line[128];
    while (1) {
        renderBoard(&game);

        if (isSolved(&game)) {
            int opt = optimalMoves(game.diskCount);
            printf("Congratulations! You solved %d disks in %d moves (optimal: %d).\n",
                   game.diskCount, game.moveCount, opt);
            printf("Press 'R' to play again or 'Q' to quit: ");
        } else {
            printHelp();
            printf("Your move: ");
        }

        if (!fgets(line, sizeof(line), stdin)) break;

        /* Trim leading whitespace */
        char *p = line;
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '\0') continue;

        char cmd = (char)toupper((unsigned char)*p);
        if (cmd == 'Q') {
            printf("Thanks for playing Tower of Hanoi!\n");
            break;
        }
        if (cmd == 'R') {
            disks = promptDiskCount();
            initGame(&game, disks);
            continue;
        }

        if (isSolved(&game)) {
            printf("Puzzle already solved! Enter 'R' to restart or 'Q' to quit.\n");
            continue;
        }

        if (cmd == 'U') {
            if (!undoMove(&game)) {
                printf("Nothing to undo.\n");
            }
            continue;
        }

        if (cmd == 'S') {
            printf("Running recursive auto-solver...\n");
            solveRecursive(&game, game.diskCount, 2, 350);
            continue;
        }

        /* Parse two-peg move like "A C", "ac", or "1 3" */
        int fromPeg = -1;
        int toPeg = -1;
        for (char *c = p; *c != '\0'; c++) {
            if (isspace((unsigned char)*c)) continue;
            int peg = parsePegChar(*c);
            if (peg == -1) {
                fromPeg = -1;
                toPeg = -1;
                break;
            }
            if (fromPeg == -1) fromPeg = peg;
            else if (toPeg == -1) {
                toPeg = peg;
                break;
            }
        }

        if (fromPeg == -1 || toPeg == -1) {
            printf("Invalid input. Use e.g. 'A C', 'U' (undo), 'S' (solve), 'R' (reset), or 'Q' (quit).\n");
            continue;
        }

        if (!makeMove(&game, fromPeg, toPeg, 1)) {
            if (fromPeg == toPeg) {
                printf("Invalid move: source and destination pegs must differ.\n");
            } else if (stackIsEmpty(&game.pegs[fromPeg])) {
                printf("Invalid move: Peg %c is empty.\n", 'A' + fromPeg);
            } else {
                printf("Invalid move: cannot place Disk %d onto smaller Disk %d on Peg %c.\n",
                       stackPeek(&game.pegs[fromPeg]),
                       stackPeek(&game.pegs[toPeg]),
                       'A' + toPeg);
            }
        }
    }

    return 0;
}
