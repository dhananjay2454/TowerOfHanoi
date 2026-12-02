# Tower of Hanoi

Interactive Tower of Hanoi implementations for Data Structures & Algorithms (DSA), featuring stack-based state management, undo history, and recursive auto-solving.

## Versions Included

1. **C Win32 GUI (`tower_of_hanoi_gui.c`)** — Native Windows graphical interface with colored disks, mouse click controls, keyboard shortcuts, and animated recursive auto-solver.
   ```powershell
   gcc -Wall -Wextra -std=c11 tower_of_hanoi_gui.c -o tower_of_hanoi_gui.exe -lgdi32 -luser32 -mwindows
   .\tower_of_hanoi_gui.exe
   ```

2. **C Console (`tower_of_hanoi.c`)** — Cross-platform terminal/ASCII version using explicit `Stack` structs.
   ```powershell
   gcc -Wall -Wextra -std=c11 tower_of_hanoi.c -o tower_of_hanoi.exe
   .\tower_of_hanoi.exe
   ```

3. **Web (`index.html`, `styles.css`, `app.js`)** — Browser-based version with click-to-move, drag-and-drop, timer, move history, and speed-adjustable auto-solver.
