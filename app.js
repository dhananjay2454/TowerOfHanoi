(() => {
  const PEG_NAMES = ["A", "B", "C"];
  const DISK_COLORS = [
    "#38bdf8",
    "#34d399",
    "#a78bfa",
    "#fbbf24",
    "#fb7185",
    "#f97316",
    "#2dd4bf",
    "#e879f9",
  ];

  const state = {
    diskCount: 3,
    pegs: [[], [], []],
    selectedPeg: null,
    moves: 0,
    history: [],
    seconds: 0,
    timerId: null,
    isSolving: false,
    solveTimerId: null,
    dragSourcePeg: null,
  };

  const els = {
    diskSlider: document.getElementById("disk-count"),
    diskBadge: document.getElementById("disk-count-value"),
    moveCount: document.getElementById("move-count"),
    optimalMoves: document.getElementById("optimal-moves"),
    timer: document.getElementById("timer"),
    undoBtn: document.getElementById("undo-btn"),
    resetBtn: document.getElementById("reset-btn"),
    solveBtn: document.getElementById("solve-btn"),
    speedSelect: document.getElementById("speed-select"),
    statusBanner: document.getElementById("status-banner"),
    pegContainers: Array.from(document.querySelectorAll(".peg-container")),
    pegStacks: [
      document.getElementById("peg-0"),
      document.getElementById("peg-1"),
      document.getElementById("peg-2"),
    ],
    moveHistory: document.getElementById("move-history"),
    historySummary: document.getElementById("history-summary"),
    winModal: document.getElementById("win-modal"),
    winMessage: document.getElementById("win-message"),
    playAgainBtn: document.getElementById("play-again-btn"),
    nextLevelBtn: document.getElementById("next-level-btn"),
  };

  function formatTime(totalSeconds) {
    const mins = String(Math.floor(totalSeconds / 60)).padStart(2, "0");
    const secs = String(totalSeconds % 60).padStart(2, "0");
    return `${mins}:${secs}`;
  }

  function setStatus(message, type = "info") {
    els.statusBanner.textContent = message;
    els.statusBanner.className = "status-banner";
    if (type === "error") els.statusBanner.classList.add("error");
    if (type === "success") els.statusBanner.classList.add("success");
  }

  function startTimer() {
    if (state.timerId !== null) return;
    state.timerId = setInterval(() => {
      state.seconds += 1;
      els.timer.textContent = formatTime(state.seconds);
    }, 1000);
  }

  function stopTimer() {
    if (state.timerId !== null) {
      clearInterval(state.timerId);
      state.timerId = null;
    }
  }

  function stopSolving() {
    if (state.solveTimerId !== null) {
      clearTimeout(state.solveTimerId);
      state.solveTimerId = null;
    }
    state.isSolving = false;
    els.solveBtn.textContent = "Auto Solve";
    els.diskSlider.disabled = false;
    updateControls();
  }

  function initGame(diskCount = state.diskCount) {
    stopSolving();
    stopTimer();

    state.diskCount = diskCount;
    state.pegs = [[], [], []];
    for (let size = diskCount; size >= 1; size--) {
      state.pegs[0].push(size);
    }
    state.selectedPeg = null;
    state.moves = 0;
    state.history = [];
    state.seconds = 0;

    els.diskSlider.value = String(diskCount);
    els.diskBadge.textContent = String(diskCount);
    els.optimalMoves.textContent = String(Math.pow(2, diskCount) - 1);
    els.timer.textContent = "00:00";
    els.winModal.classList.add("hidden");

    setStatus("Click a peg to pick up its top disk, or drag a top disk to another peg.");
    render();
  }

  function canMove(fromPeg, toPeg) {
    if (fromPeg === toPeg) return false;
    const source = state.pegs[fromPeg];
    const target = state.pegs[toPeg];
    if (source.length === 0) return false;
    if (target.length === 0) return true;
    return source[source.length - 1] < target[target.length - 1];
  }

  function executeMove(fromPeg, toPeg, recordHistory = true) {
    if (!canMove(fromPeg, toPeg)) return false;

    if (state.moves === 0 && !state.isSolving) {
      startTimer();
    }

    const disk = state.pegs[fromPeg].pop();
    state.pegs[toPeg].push(disk);
    state.moves += 1;

    if (recordHistory) {
      state.history.push({ from: fromPeg, to: toPeg, disk });
    }

    state.selectedPeg = null;
    render();
    checkWin();
    return true;
  }

  function undoMove() {
    if (state.isSolving || state.history.length === 0) return;
    const last = state.history.pop();
    const disk = state.pegs[last.to].pop();
    state.pegs[last.from].push(disk);
    state.moves = Math.max(0, state.moves - 1);
    state.selectedPeg = null;
    setStatus(`Undid move: Disk ${last.disk} returned from Peg ${PEG_NAMES[last.to]} to Peg ${PEG_NAMES[last.from]}.`);
    render();
  }

  function triggerInvalidFeedback(pegIndex, message) {
    const container = els.pegContainers[pegIndex];
    container.classList.remove("invalid-shake");
    void container.offsetWidth;
    container.classList.add("invalid-shake");
    setStatus(message, "error");
  }

  function handlePegClick(pegIndex) {
    if (state.isSolving) return;

    if (state.selectedPeg === null) {
      if (state.pegs[pegIndex].length === 0) {
        triggerInvalidFeedback(pegIndex, `Peg ${PEG_NAMES[pegIndex]} is empty.`);
        return;
      }
      state.selectedPeg = pegIndex;
      const topDisk = state.pegs[pegIndex][state.pegs[pegIndex].length - 1];
      setStatus(`Selected Disk ${topDisk} from Peg ${PEG_NAMES[pegIndex]}. Choose a destination peg.`);
      render();
      return;
    }

    if (state.selectedPeg === pegIndex) {
      state.selectedPeg = null;
      setStatus("Selection cleared.");
      render();
      return;
    }

    const fromPeg = state.selectedPeg;
    if (canMove(fromPeg, pegIndex)) {
      const movedDisk = state.pegs[fromPeg][state.pegs[fromPeg].length - 1];
      executeMove(fromPeg, pegIndex);
      if (!isSolved()) {
        setStatus(`Moved Disk ${movedDisk} from Peg ${PEG_NAMES[fromPeg]} to Peg ${PEG_NAMES[pegIndex]}.`);
      }
    } else {
      triggerInvalidFeedback(
        pegIndex,
        `Invalid move: cannot place a larger disk on top of a smaller disk on Peg ${PEG_NAMES[pegIndex]}.`
      );
      state.selectedPeg = null;
      render();
    }
  }

  function isSolved() {
    return state.pegs[2].length === state.diskCount;
  }

  function checkWin() {
    if (!isSolved()) return;

    stopTimer();
    const wasAutoSolved = state.isSolving;
    if (wasAutoSolved) {
      stopSolving();
    }

    const optimal = Math.pow(2, state.diskCount) - 1;
    const isOptimal = state.moves === optimal;
    const summary = wasAutoSolved
      ? `Auto-solver completed ${state.diskCount} disks in ${state.moves} moves.`
      : `You solved ${state.diskCount} disks in ${state.moves} moves (${formatTime(state.seconds)}). Optimal is ${optimal}${isOptimal ? " — Perfect!" : "."}`;

    setStatus(summary, "success");
    els.winMessage.textContent = summary;
    els.nextLevelBtn.style.display = state.diskCount < 8 ? "inline-block" : "none";
    els.winModal.classList.remove("hidden");
  }

  /**
   * Computes the optimal sequence of moves from any valid board state
   * to move all disks onto the target peg.
   */
  function computeMovesFromCurrentState(targetPeg = 2) {
    const simPegs = state.pegs.map((peg) => [...peg]);
    const moves = [];

    function findDiskPeg(diskSize) {
      for (let p = 0; p < 3; p++) {
        if (simPegs[p].includes(diskSize)) return p;
      }
      return -1;
    }

    function solveDisk(diskSize, destination) {
      if (diskSize < 1) return;
      const currentPeg = findDiskPeg(diskSize);
      if (currentPeg === destination) {
        solveDisk(diskSize - 1, destination);
        return;
      }
      const auxiliary = 3 - currentPeg - destination;
      solveDisk(diskSize - 1, auxiliary);
      simPegs[currentPeg].pop();
      simPegs[destination].push(diskSize);
      moves.push([currentPeg, destination]);
      solveDisk(diskSize - 1, destination);
    }

    solveDisk(state.diskCount, targetPeg);
    return moves;
  }

  function startAutoSolve() {
    if (state.isSolving) {
      stopSolving();
      setStatus("Auto-solve paused. You can continue playing or reset.");
      return;
    }

    if (isSolved()) {
      initGame(state.diskCount);
    }

    const plannedMoves = computeMovesFromCurrentState(2);
    if (plannedMoves.length === 0) return;

    state.isSolving = true;
    state.selectedPeg = null;
    els.solveBtn.textContent = "Stop Solve";
    els.diskSlider.disabled = true;
    updateControls();
    setStatus(`Auto-solving in ${plannedMoves.length} optimal steps...`);
    render();

    let stepIndex = 0;
    function step() {
      if (!state.isSolving || stepIndex >= plannedMoves.length) {
        stopSolving();
        return;
      }
      const [from, to] = plannedMoves[stepIndex++];
      executeMove(from, to, true);

      if (state.isSolving && stepIndex < plannedMoves.length) {
        const delay = Number(els.speedSelect.value);
        state.solveTimerId = setTimeout(step, delay);
      }
    }

    const initialDelay = Math.min(250, Number(els.speedSelect.value));
    state.solveTimerId = setTimeout(step, initialDelay);
  }

  function updateControls() {
    els.moveCount.textContent = String(state.moves);
    els.undoBtn.disabled = state.isSolving || state.history.length === 0;
  }

  function renderHistory() {
    els.moveHistory.innerHTML = "";
    state.history.forEach((entry) => {
      const li = document.createElement("li");
      li.textContent = `Disk ${entry.disk}: ${PEG_NAMES[entry.from]} → ${PEG_NAMES[entry.to]}`;
      els.moveHistory.appendChild(li);
    });
    els.historySummary.textContent = `${state.history.length} move${state.history.length === 1 ? "" : "s"} recorded`;
    els.moveHistory.scrollTop = els.moveHistory.scrollHeight;
  }

  function render() {
    updateControls();
    renderHistory();

    els.pegContainers.forEach((container, pegIndex) => {
      container.classList.toggle("selected", state.selectedPeg === pegIndex);
      const stackEl = els.pegStacks[pegIndex];
      stackEl.innerHTML = "";

      const pegDisks = state.pegs[pegIndex];
      pegDisks.forEach((diskSize, idx) => {
        const isTop = idx === pegDisks.length - 1;
        const diskEl = document.createElement("div");
        diskEl.className = "disk";
        if (isTop) diskEl.classList.add("top-disk");
        if (isTop && state.selectedPeg === pegIndex) diskEl.classList.add("lifted");

        const minWidth = 34;
        const maxWidth = 88;
        const widthPct =
          state.diskCount === 1
            ? maxWidth
            : minWidth + ((diskSize - 1) / (state.diskCount - 1)) * (maxWidth - minWidth);

        diskEl.style.width = `${widthPct}%`;
        diskEl.style.background = DISK_COLORS[(diskSize - 1) % DISK_COLORS.length];
        diskEl.textContent = String(diskSize);

        if (isTop && !state.isSolving) {
          diskEl.draggable = true;
          diskEl.addEventListener("dragstart", (e) => {
            state.dragSourcePeg = pegIndex;
            state.selectedPeg = pegIndex;
            e.dataTransfer.effectAllowed = "move";
            e.dataTransfer.setData("text/plain", String(pegIndex));
          });
          diskEl.addEventListener("dragend", () => {
            state.dragSourcePeg = null;
            els.pegContainers.forEach((c) => c.classList.remove("drag-over"));
          });
        }

        stackEl.appendChild(diskEl);
      });
    });
  }

  // Event listeners
  els.pegContainers.forEach((container, pegIndex) => {
    container.addEventListener("click", () => handlePegClick(pegIndex));

    container.addEventListener("keydown", (e) => {
      if (e.key === "Enter" || e.key === " ") {
        e.preventDefault();
        handlePegClick(pegIndex);
      }
    });

    container.addEventListener("dragover", (e) => {
      if (state.isSolving || state.dragSourcePeg === null) return;
      e.preventDefault();
      container.classList.add("drag-over");
    });

    container.addEventListener("dragleave", () => {
      container.classList.remove("drag-over");
    });

    container.addEventListener("drop", (e) => {
      e.preventDefault();
      container.classList.remove("drag-over");
      if (state.isSolving || state.dragSourcePeg === null) return;

      const fromPeg = state.dragSourcePeg;
      state.dragSourcePeg = null;
      if (fromPeg === pegIndex) {
        state.selectedPeg = null;
        render();
        return;
      }

      if (canMove(fromPeg, pegIndex)) {
        const movedDisk = state.pegs[fromPeg][state.pegs[fromPeg].length - 1];
        executeMove(fromPeg, pegIndex);
        if (!isSolved()) {
          setStatus(`Moved Disk ${movedDisk} from Peg ${PEG_NAMES[fromPeg]} to Peg ${PEG_NAMES[pegIndex]}.`);
        }
      } else {
        triggerInvalidFeedback(
          pegIndex,
          `Invalid move: cannot place a larger disk on top of a smaller disk on Peg ${PEG_NAMES[pegIndex]}.`
        );
        state.selectedPeg = null;
        render();
      }
    });
  });

  els.diskSlider.addEventListener("input", (e) => {
    initGame(Number(e.target.value));
  });

  els.undoBtn.addEventListener("click", undoMove);
  els.resetBtn.addEventListener("click", () => initGame(state.diskCount));
  els.solveBtn.addEventListener("click", startAutoSolve);

  els.playAgainBtn.addEventListener("click", () => initGame(state.diskCount));
  els.nextLevelBtn.addEventListener("click", () => {
    const nextCount = Math.min(8, state.diskCount + 1);
    initGame(nextCount);
  });

  document.addEventListener("keydown", (e) => {
    if (e.key === "1") handlePegClick(0);
    else if (e.key === "2") handlePegClick(1);
    else if (e.key === "3") handlePegClick(2);
    else if (e.key.toLowerCase() === "r" && !e.ctrlKey && !e.metaKey) initGame(state.diskCount);
    else if ((e.key.toLowerCase() === "z" && (e.ctrlKey || e.metaKey)) || e.key.toLowerCase() === "u") {
      e.preventDefault();
      undoMove();
    }
  });

  initGame(3);
})();
