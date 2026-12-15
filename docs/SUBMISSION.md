# QNX Health Monitor: Devpost submission

**Category:** Developer Tooling & Host Tools

**Elevator pitch:** Memory usage fell below 16%, but two earlier readings crossed 25%. QNX Health Monitor lets CI catch both warnings after the system recovers.

## About the project

### Why the last reading wasn't enough

The last two samples in my QNX demo showed memory usage below 16%. The host script still returned exit code `4`. Two earlier samples had crossed the 25% warning threshold, and I wanted CI to catch that even after memory use returned to normal.

### Why I built it

I wanted to check memory use right after boot, even on a QNX image without a profiler. I wrote a small C program I can copy to the target and run over SSH. It needs no third-party libraries. I keep the reporting script on the host so I can change how I inspect a capture without rebuilding the target binary.

### What I measured in QEMU

I built the x86-64 binary with QNX SDP 8.0 and ran it on QNX OS 8.0.0 in a 1 GiB VM. I took two samples per run, 500 ms apart.

Memory usage started at 15.85%. I allocated 160 MiB of shared memory and measured 31.43% and 31.39%. With `--warn 25 --fail-on warn`, the target returned `4`. After I freed the memory, the recovery run passed. The [host script](../tools/summarize.sh) read all six samples across the three runs and counted both warnings.

### What I fixed during testing

During testing, I found that an interrupted check could report success before it had collected all the requested samples. I changed the monitor to return `2` when a finite run ends early or QNX can't provide a memory reading. I verified both cases in the VM by interrupting a run and simulating a missing reading in a test build.

### How the QNX probe works

The [probe](../src/probe_qnx.c) gets physical RAM ranges from the QNX syspage and free memory from procfs. I use `ClockCycles()` to check how far each sample falls behind schedule. The `clock` field tells me if it fell back to the monotonic clock. This measures the monitor's own timing, not whether another application met its deadlines.

### Replay the six samples

From the repository root on macOS or Linux, run this without installing QNX:

```sh
./tools/summarize.sh < examples/qnx-memory-demo.jsonl
```

Expect `worst=warn samples=6 critical=0 warn=2` and exit code `4`. To repeat the allocation and recovery in your own VM, follow the [codelab](../docs/CODELAB.md).

## Build and run instructions

QNX SDP 8.0, GCC 12.2.0, target ABI `gcc_ntox86_64`; verified on QNX OS 8.0.0 x86-64 in QEMU. Source `qnxsdp-env.sh`, run `make qnx QNX_ABI=gcc_ntox86_64`, copy `healthmon-qnx` to the guest via SSH, and run `/tmp/healthmon-qnx -n 6 -i 1000`. Use the [codelab](CODELAB.md) to repeat the controlled memory test end to end, and see [QNX evidence](QNX-EVIDENCE.md) for the exact compiler command and output. AArch64 was cross-compiled separately, not run on hardware.

## AI tools used

Pickle AI helped plan setup. I used Aside (OpenAI) for code changes, debugging, testing and submission materials, Humanizer for script editing, Kokoro for narration, and Whisper and WhisperX for transcript and timing checks.
