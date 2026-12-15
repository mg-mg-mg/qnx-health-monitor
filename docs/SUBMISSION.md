# QNX Health Monitor: Devpost submission

**Category:** Developer Tooling & Host Tools

**Elevator pitch:** Catch memory and timing regressions during QNX 8.0 bring-up with one target binary, a readable host report, and a CI exit code.

## About the project

### What happens when a build boots but uses more memory?

An industrial controller can boot successfully and still be a bad build: memory headroom may have shrunk, or a periodic sampling loop may be falling behind. On an early QNX image, there may be no profiler or dashboard to check that. QNX Health Monitor turns those checks into a repeatable gate, so an engineer or a CI job can detect a regression before moving on to deeper debugging.

### From target sample to a CI verdict

Run one binary with no third-party runtime dependencies on the target. It emits JSON Lines or CSV with physical-memory usage, its own CPU use, and sampling lateness. Configurable thresholds determine health. The target can return a nonzero exit code to CI; the host-side shell summarizer turns a captured run into readable rows and severity counts. No dashboard, agent, or service needs to run on the target.

### What happened on QNX 8.0

I cross-compiled with QNX SDP 8.0 and ran the binary on QNX OS 8.0.0 x86-64 in QEMU. On that VM, a controlled 160 MiB shared-memory load moved measured usage from 15.85% to a peak of 31.43%. The configured 25% warning threshold triggered `warn` and exit code `4`. Removing the load returned usage to 15.75% and `ok`. The host reported two warnings out of six samples, even though the last sample was healthy. Replay the exact capture on macOS or Linux with `./tools/summarize.sh < examples/qnx-memory-demo.jsonl`. The expected exit code is `4`. These are observed VM results, not hardware latency benchmarks. The tool measures its own sample lateness, not application deadline compliance.

### Why QNX matters

[`src/probe_qnx.c`](../src/probe_qnx.c) uses `ClockCycles()` to timestamp samples and combines physical RAM ranges from the QNX syspage with free RAM reported by QNX procfs. The output labels the actual clock source, so a monotonic-clock fallback is not mistaken for the cycle counter. The native target binary supports `SCHED_FIFO` when the system permits it. [`Makefile`](../Makefile) builds it with `qcc`, while [`tools/summarize.sh`](../tools/summarize.sh) runs on the host.

## Build and run instructions

QNX SDP 8.0, GCC 12.2.0, target ABI `gcc_ntox86_64`; verified on QNX OS 8.0.0 x86-64 in QEMU. Source `qnxsdp-env.sh`, run `make qnx QNX_ABI=gcc_ntox86_64`, copy `healthmon-qnx` to the guest via SSH, and run `/tmp/healthmon-qnx -n 6 -i 1000`. Use the [codelab](CODELAB.md) to repeat the controlled memory test end to end, and see [QNX evidence](QNX-EVIDENCE.md) for the exact compiler command and output. AArch64 was cross-compiled separately, not run on hardware.

## AI tools used

Pickle AI helped plan setup. I used Aside (OpenAI) for code changes, debugging, testing and submission materials, Humanizer for script editing, Kokoro for narration, and Whisper and WhisperX for transcript and timing checks.
