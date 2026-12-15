# QNX 8.0 build and run evidence

## Host and compiler

Apple Silicon macOS host, with the QNX SDP 8.0 Linux x86-64 toolchain in an Ubuntu 22.04 container. Target: QEMU x86-64. The `qcc -V` output listed QNX GCC 12.2.0 and the `gcc_ntox86_64` target.

```sh
qcc -Vgcc_ntox86_64 -std=c99 -Wall -Wextra -Werror -O2 -o healthmon-qnx src/main.c src/health.c src/probe_posix.c src/probe_qnx.c src/format.c src/rt.c -lm
```

## QNX guest identity and self-test

```text
QNX noname 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64
self-test: PASS
```

## Six samples at a one-second interval

Guest command: `/tmp/healthmon-qnx -n 6 -i 1000`

```jsonl
{"sample":0,"t_ms":0,"interval_ms":1000,"self_cpu_pct":0.00,"mem_pct":15.82,"jitter_ms":0.0,"clock":"qnx","health":"ok"}
{"sample":1,"t_ms":1004,"interval_ms":1000,"self_cpu_pct":0.00,"mem_pct":15.72,"jitter_ms":5.0,"clock":"qnx","health":"ok"}
{"sample":2,"t_ms":2009,"interval_ms":1000,"self_cpu_pct":0.00,"mem_pct":15.72,"jitter_ms":4.7,"clock":"qnx","health":"ok"}
{"sample":3,"t_ms":3013,"interval_ms":1000,"self_cpu_pct":0.00,"mem_pct":15.72,"jitter_ms":3.4,"clock":"qnx","health":"ok"}
{"sample":4,"t_ms":4016,"interval_ms":1000,"self_cpu_pct":0.00,"mem_pct":15.72,"jitter_ms":3.6,"clock":"qnx","health":"ok"}
{"sample":5,"t_ms":5020,"interval_ms":1000,"self_cpu_pct":0.00,"mem_pct":15.72,"jitter_ms":3.9,"clock":"qnx","health":"ok"}
```

```text
summary samples=6 worst=ok max_self_cpu_pct=0.00 max_mem_pct=15.82 max_jitter_ms=4.98 interval_ms=1000 clock=qnx fail_on=never
```

All six samples reported `"clock":"qnx"`, which means QNX `ClockCycles()` drove the timestamps. The memory percentage uses QNX RAM ranges and available physical memory reported by procfs. These are VM measurements, not a hardware latency benchmark.

## CI gate check

Guest command: `/tmp/healthmon-qnx -n 6 -i 100 --jitter-warn 0.1 --fail-on warn >/dev/null`. The deliberately low threshold exercises the gate; it is not a recommended production threshold.

```text
summary samples=6 worst=critical max_self_cpu_pct=0.00 max_mem_pct=15.81 max_jitter_ms=6.18 interval_ms=100 clock=qnx fail_on=warn
Gate exit status: 4
```

## Controlled memory load and recovery

Video run: QEMU with 1 GiB RAM, two samples every 500 ms per phase. The warning and critical limits were 25% and 35%. The test allocated 160 MiB in shared memory, then removed the file. [Guest commands](CODELAB.md) · [All six original JSON rows](../examples/qnx-memory-demo.jsonl)

```text
summary samples=2 worst=ok max_self_cpu_pct=0.00 max_mem_pct=15.85 max_jitter_ms=6.03 interval_ms=500 clock=qnx fail_on=warn
summary samples=2 worst=warn max_self_cpu_pct=0.00 max_mem_pct=31.43 max_jitter_ms=3.72 interval_ms=500 clock=qnx fail_on=warn
CI exit: 4
summary samples=2 worst=ok max_self_cpu_pct=0.00 max_mem_pct=15.75 max_jitter_ms=7.13 interval_ms=500 clock=qnx fail_on=warn
```

The second loaded sample was 31.39%; the peak was 31.43%. A separate 250 ms rehearsal peaked at 31.39%. The two runs are not a single time series.

## Host replay of the video samples

```text
$ ./tools/summarize.sh < examples/qnx-memory-demo.jsonl
sample         t_ms   self_cpu      mem    jitter  health
0                 0       0.00    15.85       0.0  ok
1               506       0.00    15.85       6.0  ok
0                 0       0.00    31.43       0.0  warn
1               503       0.00    31.39       3.7  warn
0                 0       0.00    15.75       0.0  ok
1               507       0.00    15.72       7.1  ok
worst=warn samples=6 critical=0 warn=2
```

The host returned 4, retaining the warning after recovery. The video capture preceded the error-handling patch. After that patch the QNX self-test and normal sampling were rechecked, a test build with a simulated missing reading returned 2, and interrupting a ten-sample run after its first reading returned 2.

## Repeatability check after the error-handling patch

The guest test block in `CODELAB.md` was rerun with the revised x86-64 build. Per-phase peak memory was 15.87%, 31.57%, then 15.90%. The loaded phase returned 4 and recovery returned 0. Exact memory percentages vary across runs; the regression check is the observed `ok → warn → ok` transition and the exit status, not equality to a fixed percentage.
