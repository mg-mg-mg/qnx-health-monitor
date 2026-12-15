# Architecture

| File | Responsibility |
| --- | --- |
| `src/main.c` | Parses options, handles signals, runs the sampling loop, and turns a run's worst health into an exit status. |
| `src/probe_posix.c` | Provides the host clock and host memory probe, plus shared process CPU and sleep functions. |
| `src/probe_qnx.c` | Supplies the QNX sampling clock using `ClockCycles()` and reads memory from syspage RAM ranges and procfs. |
| `src/health.c` | Validates thresholds, classifies samples, and implements `--self-test`. |
| `src/format.c` | Formats JSON and CSV samples and supplies metric text for the run summary. |
| `src/rt.c` | Requests `SCHED_FIFO` scheduling at the selected priority. |
| `tools/summarize.sh` | Reads the monitor's JSON lines on the host and prints a table, severity counts, and a verdict through its exit status. |
| `tests/run-tests.sh` | Exercises the host CLI, its output, and the summarizer. |

## Sampling loop

1. `main()` parses options, installs signal handlers, and requests `SCHED_FIFO` if `--rt` is set. If the request fails, it prints a warning and continues.
2. `take_samples()` records starting process CPU time and starts the sampling clock. It emits the first sample immediately with zero elapsed time, self CPU, and jitter. For subsequent samples it calls `probe_sleep()`, `probe_clock_read()`, and `probe_cpu_seconds()`.
3. For each sample it calls `probe_memory_pct()`, computes the process CPU share and sampling lateness, calls `classify()`, then emits the row unless `--quiet` is set. It tracks the maximum observed metrics and worst health.
4. At the sample limit or after SIGINT or SIGTERM, `main()` prints the summary to stderr unless `--no-summary` is set. It applies `--fail-on` to the worst health seen over the run.

## Sampling clocks

The host uses `CLOCK_MONOTONIC` and labels samples `posix`. The QNX build uses `ClockCycles()`; at start-up it spends one deliberate 250 ms window measuring the counter against `CLOCK_MONOTONIC` to obtain the counter frequency, then derives every later timestamp from cycle deltas alone. A dedicated window is used because a short first sample gap makes the ratio noisy, and the syspage `cycles_per_sec` field is not used so the build does not depend on the syspage layout. If the window yields no usable ratio, the clock falls back to `CLOCK_MONOTONIC` for that run and every sample is labelled `qnx-monotonic` instead of `qnx`, so a reader can tell which source produced the timestamps.

## Health model

| Metric | Role |
| --- | --- |
| `mem_pct` | System memory used as a percentage. The warning and critical thresholds default to 70% and 90%. |
| `jitter_ms` | The measured gap between samples minus the configured interval, floored at zero. This axis is enabled by `--jitter-warn`. The critical threshold defaults to three times the warning threshold. |
| `self_cpu_pct` | The monitor's CPU time as a percentage of elapsed time between samples. It is reported and excluded from classification. |

A value at or above the critical threshold is `critical`. A value at or above the warning threshold is `warn` if it falls below critical. Otherwise the axis is `ok`. The sample takes the worst severity across the enabled axes, and the run retains the worst severity across samples. The portable host can emit `null` if no memory metric is available. On QNX a missing reading is an error (status 2). An interrupted finite run also returns 2; watch mode can be stopped normally. Check the process exit status before relying on a partial summary.

## Host and target

The host build uses a C99 compiler and POSIX interfaces. It can sample the host or summarize JSON captured from either build with `tools/summarize.sh`. `make qnx` uses QNX SDP 8.0 to cross-compile `healthmon-qnx` for `aarch64le` by default. Run that binary on the QNX target, then send its stdout to the host for summarizing or archiving.

## Limits

- System-wide CPU load per process is not sampled. QNX does not expose a POSIX system-load counter, and reading it per process would need `/proc` scraping that is easy to get wrong; the tool reports memory pressure and sampling lateness instead, plus its own CPU cost.
- `mem_pct` reports `null` when the platform cannot supply page counts, and a null reading contributes no severity.
- The jitter axis measures the monitor's own wake-up lateness, so it is only meaningful while the monitor is the process whose timing you care about, or as a proxy for scheduler pressure on a loaded target.

## What is verified where

The host checks verify the C99 build and exercise the POSIX clock. `make test` runs 12 checks covering the self-test, JSON and CSV output, signal handling, exit statuses, and the summarizer. The QNX build, the `ClockCycles()` path, and scheduling behavior on a QNX 8.0 target need target evidence. [QNX evidence sheet](QNX-EVIDENCE.md)
