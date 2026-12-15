# Reproduce the submitted demo

The video uses the x86-64 QEMU guest, a controlled 160 MiB allocation, and a 25% warning threshold. See [the codelab](CODELAB.md) for the commands and [the captured output](QNX-EVIDENCE.md) for the measured results. The six original rows can be replayed with `./tools/summarize.sh < examples/qnx-memory-demo.jsonl`. A return code of 4 is expected.

## Optional experiment: scheduling under contention

The following is an alternative exercise, not the submitted video or a claim about the measurements above.

### Show contention

Start the monitor in the first guest shell and show its idle `ok` readings.

```sh
./healthmon-qnx -w -i 200 --jitter-warn 40
```

In a second guest shell, start a CPU-bound job and save its PID in that shell.

```sh
while :; do :; done &
load_pid=$!
```

Return to the first shell and point to rising jitter and the change from `ok` to `warn` when a sample reaches 40 ms of lateness.

### Gate, then recover

With the competing job still running, press Ctrl-C in the first shell to stop watch mode and type the gate command. It keeps the jitter axis enabled, so the exit status reflects sampling lateness the way a bring-up or CI job would receive it.

```sh
./healthmon-qnx -n 20 -i 100 --jitter-warn 40 --fail-on warn > /dev/null; echo $?
```

Show the status. `4` means a warning or critical sample was seen; `0` means every sample stayed below the threshold. Then stop the competing job in the second shell and run one more watch to show jitter back at baseline.

```sh
kill "$load_pid"
```

### Summarize on the host

In the host terminal, stream a fresh run into the host summarizer. Confirm the run finished before you trust the table; the summarizer's exit status describes the data, not the link.

```sh
ssh root@target "/tmp/healthmon-qnx -n 200 -i 100" | ./tools/summarize.sh
```
