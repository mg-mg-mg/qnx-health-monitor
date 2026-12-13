# QNX Health Monitor

A dependency-free health monitor for QNX 8.0 targets that samples system memory pressure and its own sampling lateness, prints one JSON object per line by default, and exits nonzero when a threshold trips under the selected `--fail-on` policy, so a bring-up engineer or a CI job gets a verdict without installing a profiler.

## The problem it solves

During QNX 8.0 board bring-up, there may be no profiler or dashboard on the target. One binary answers two questions. Is this target under memory pressure, and is the sampling loop keeping its timing promise?

## Why QNX and real-time timing

The monitor reports sampling lateness (jitter) as a first-class metric. `--rt` can raise the monitor to `SCHED_FIFO` priority so other work is less likely to delay its samples. The QNX build measures timing with QNX's high-resolution `ClockCycles()` counter.

## Features

- Finite runs and continuous watch mode.
- JSON lines by default, with CSV available.
- Configurable memory and jitter thresholds, with optional CI exit codes.
- Optional `SCHED_FIFO` scheduling and an end-of-run summary on stderr.
- Host-side pipeline that sends target JSON over SSH to `tools/summarize.sh` for a table, severity counts, and an exit status.

## Build and run

### Host

Use `cc` with C99 support and `make`.

```sh
make
make test
./healthmon -n 6 -i 1000
```

### QNX 8.0

| Setting | Value |
| --- | --- |
| QNX version | QNX SDP 8.0 (QNX Everywhere) |
| Toolchain | `qcc -Vgcc_ntoaarch64le` with the default `QNX_ABI` |
| Target | `aarch64le`, QEMU or Raspberry Pi 5 class hardware |

Replace `<target>` with the target's SSH address.

```sh
. ~/qnx800/qnxsdp-env.sh
make qnx
scp healthmon-qnx root@<target>:/tmp/
ssh root@<target> "/tmp/healthmon-qnx -n 6 -i 1000"
```

With the QNX QEMU target from QNX Everywhere, follow the QNX SDP 8.0 Quick Start guide, then run the same binary inside the guest.

## Usage

```text
Usage: healthmon [options]
  -n, --samples N          samples (default 5, 0 watches until stopped)
  -w                     watch continuously, like --samples 0
  -i, --interval-ms MS    interval (default 1000)
      --warn PCT          memory warn threshold (default 70)
      --critical PCT      memory critical threshold (default 90)
      --jitter-warn MS    enable jitter health at this threshold
      --jitter-critical MS  critical jitter (default 3x jitter warn)
      --fail-on MODE      never, warn, or critical (default never)
  -f, --format FMT        json or csv (default json)
      --no-summary       suppress the stderr summary
      --rt PRIO          try SCHED_FIFO before sampling
  -q, --quiet            suppress samples and the CSV header
  -v, --version          show the version and clock source
  -h, --help             show this help
      --self-test        run unit checks
```

| Exit code | Meaning |
| --- | --- |
| `0` | OK under the selected `--fail-on` policy. |
| `2` | Usage or I/O error. |
| `3` | A critical sample was seen with `--fail-on critical`. |
| `4` | A warning or critical sample was seen with `--fail-on warn`. |

`--self-test` returns `1` if a unit check fails.

## Output

JSON from `./healthmon -n 1` on the host.

```json
{"sample":0,"t_ms":0,"interval_ms":1000,"self_cpu_pct":0.00,"mem_pct":33.19,"jitter_ms":0.0,"clock":"posix","health":"ok"}
```

CSV from `./healthmon -f csv -n 2 -i 100` on the host.

```csv
sample,t_ms,interval_ms,self_cpu_pct,mem_pct,jitter_ms,clock,health
0,0,100,0.00,33.19,0.0,posix,ok
1,100,100,0.00,33.19,0.2,posix,ok
```

The one-sample JSON run printed this summary to stderr.

```text
summary samples=1 worst=ok max_self_cpu_pct=0.00 max_mem_pct=33.19 max_jitter_ms=0.00 interval_ms=1000 clock=posix fail_on=never
```

Capture a target run and pass it to the host summarizer. Check the capture status first: a run that dies mid-stream still parses, so the exit status of `ssh` is what tells you the capture failed.

```sh
ssh root@target "/tmp/healthmon-qnx -n 200 -i 100" > run.jsonl || { echo "capture failed" >&2; exit 1; }
./tools/summarize.sh < run.jsonl
```

`tools/summarize.sh` exits `3` when a critical sample is present, `4` when a warning is present, `2` on malformed or empty input, and `0` otherwise, so the pipeline can gate a build.

`clock` is `qnx` when the QNX cycle counter drives the timestamps, `qnx-monotonic` when that counter could not be calibrated and `CLOCK_MONOTONIC` was used instead, and `posix` on the host build.

## How it works

- `mem_pct` is the percentage of system memory in use. It warns at 70% and is critical at 90% by default. Use `--warn` and `--critical` to change those thresholds.
- `jitter_ms` is the amount by which the time between samples exceeds the configured interval, with a floor of zero. Jitter contributes to health only when `--jitter-warn` is given. `--jitter-critical` defaults to three times the warning threshold.
- `self_cpu_pct` is the monitor's own CPU time as a percentage of the elapsed time between samples, printed with two decimals so that sub-0.1% overhead is still visible. The monitor reports it on every sample and never classifies it.

Each sample takes the worst severity across the enabled axes, in order `ok`, `warn`, `critical`. A threshold applies as soon as its value is reached. The run retains its worst sample for the summary and the selected exit policy.

## QNX evidence

`src/probe_qnx.c` implements the `ClockCycles()` clock, and the `qnx` Makefile target builds `healthmon-qnx`. The entrant fills in the build and run evidence sheet when the binary runs on QNX 8.0. [QNX clock source](src/probe_qnx.c) · [Makefile](Makefile) · [QNX evidence sheet](docs/QNX-EVIDENCE.md)

## Verified / not verified

| Check | Status |
| --- | --- |
| Host build | Verified on this machine with a C99 compiler. |
| Host self-test | Verified on this machine. |
| Host integration suite | All 12 checks verified on this machine. The count includes the self-test and summarizer checks. |
| Host summarizer | Verified on this machine for severity counts, exit statuses, and malformed input. |
| Host CI recipe | `ci/host-ci.yml` runs the same host checks on `ubuntu-latest`; copy it to `.github/workflows/ci.yml` to enable it. |
| QNX target build and run | Not verified by this repository's automated checks. |

## License

MIT.
