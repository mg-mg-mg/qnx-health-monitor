# QNX 8.0 build and run evidence

**This sheet is unverified until the entrant replaces the slots below with evidence from a QNX 8.0 build and target run.**

## Host OS and compiler

`TO FILL: <paste the host OS and version plus the host C compiler version line>`

## QNX compiler

`TO FILL: <paste qcc --version output or the exact qcc command line printed by make qnx>`

## QNX target identity

`TO FILL: <paste uname -a output from the QNX target>`

## QNX sample run

`TO FILL: <paste the target command and real JSON sample output, including the clock field and stderr summary>`

## Demo video

`TO FILL: <paste the public YouTube URL>`

## Three sentences a reviewer can quote

1. `TO FILL: <complete this sentence with the recorded values>`
   “QNX SDP 8.0 built `healthmon-qnx` for [target ABI] using [exact qcc command].”
2. `TO FILL: <complete this sentence with the recorded values>`
   “On [QNX 8.0 target identified by uname -a], [sample command] produced JSON lines.”
3. `TO FILL: <complete this sentence with the recorded values — paste the clock value exactly as printed; qnx means the cycle counter drove the timestamps, qnx-monotonic means the run fell back to CLOCK_MONOTONIC>`
   “Target sample [sample number] reported `"clock":"qnx"`, the clock backed by `ClockCycles()` in `src/probe_qnx.c`.”
