# Devpost submission

**Project name** QNX Health Monitor  
**Category** Developer Tooling & Host Tools

## Description

QNX Health Monitor gives board bring-up engineers a way to check system memory pressure and whether the monitor's sampling loop is keeping its interval. A single binary reports memory use, sampling lateness, and its own CPU use. Each sample is one JSON line by default, and CSV is available for spreadsheet use. A CI job can fail on warning or critical health, and a host-side shell script can turn a captured run into a table and severity counts.

## How this uses QNX

On QNX 8.0, `src/probe_qnx.c` reads `ClockCycles()` and calibrates the counter against `CLOCK_MONOTONIC` to measure sample timing. The `qnx` Makefile target uses `qcc` with the QNX SDP 8.0 `gcc_ntoaarch64le` toolchain by default. The `--rt` option requests `SCHED_FIFO` so the monitor can sample at a configured real-time priority when the target permits it.

## Build and run in one line

```sh
. ~/qnx800/qnxsdp-env.sh && make qnx && scp healthmon-qnx root@target:/tmp/ && ssh root@target "/tmp/healthmon-qnx -n 6 -i 1000"
```

Use the QNX target's SSH address in place of `target` if needed.

## Repository

[https://github.com/mg-mg-mg/qnx-health-monitor](https://github.com/mg-mg-mg/qnx-health-monitor)

## Devpost required fields checklist

- [ ] Enter the project name and a short tagline.
- [ ] Select **Developer Tooling & Host Tools**.
- [ ] Paste the project description and the explanation of how it uses QNX.
- [ ] Enter the technologies used, including C and QNX SDP 8.0.
- [ ] Add the public source repository link and the build and run command.
- [ ] Complete the [QNX build and run evidence](QNX-EVIDENCE.md) in the repository.
- [ ] Add the public YouTube demo URL.
- [ ] Complete the entrant and team information in Devpost.

**Submit only after the QNX build/run evidence and the public YouTube URL are in place.**
