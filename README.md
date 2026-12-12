# qnx-health-monitor

A small POSIX health monitor for **QNX 8.0** targets. It samples process
CPU use and system memory pressure, classifies each sample as
`ok` / `warn` / `critical`, and emits one JSON object per line, so the
output can be piped into a logger or a host-side dashboard during
bring-up and field diagnostics.

Only POSIX interfaces are used (`sysconf`, `times`, `clock_gettime`,
`nanosleep`); the non-POSIX `_SC_PHYS_PAGES` / `_SC_AVPHYS_PAGES`
constants are compile-time guarded, so the build does not depend on
them. The same source is written for the QNX SDP 8.0 `qcc` driver
(QEMU or hardware target) and builds with a host `cc` for testing.
Host build and self-test are verified; the QNX target build/run
evidence is recorded in the submission package once captured.
The QNX connection is in `src/qnx_monitor.c` and the `qnx` Makefile
target — not just in this README.

## Build and run

- **QNX version:** QNX SDP 8.0 (QNX Everywhere, free for non-commercial use)
- **Target:** aarch64le QEMU (or Raspberry Pi class hardware);
  x86_64 QEMU also supported
- **Toolchain:** `qcc` from QNX SDP 8.0

```sh
# On the host, with QNX SDP 8.0 installed and qnxsdp-env.sh sourced:
make qnx                                # aarch64le
make qnx QNX_TARGET=gcc_ntox86_64       # x86_64 QEMU

# Copy to the target and run:
scp qnx-health-monitor-qnx root@<target>:/tmp/
ssh root@<target> /tmp/qnx-health-monitor-qnx --samples 10 --interval-ms 500
```

Host test build (no QNX SDP needed):

```sh
make test                               # builds + runs --self-test
./qnx-health-monitor --samples 5 --interval-ms 1000
```

Example output:

```json
{"sample":0,"cpu_pct":0.0,"mem_pct":42.1,"health":"ok"}
{"sample":1,"cpu_pct":83.5,"mem_pct":55.0,"health":"warn"}
```

## How it works

- CPU: process user+system time from `times()`, divided by monotonic
  wall time between samples.
- Memory: `sysconf(_SC_PHYS_PAGES)` vs `sysconf(_SC_AVPHYS_PAGES)`.
- Classification: `warn` above 70% on either axis, `critical` above 90%.

## License

MIT — see `LICENSE`.
