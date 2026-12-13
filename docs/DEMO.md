# Three-minute recording script

## 0:00–0:20 | The problem

Show the host terminal and the QNX guest. Say, “During QNX board bring-up I have no profiler or dashboard. I need one binary to tell me whether memory is under pressure and whether my sampling loop is waking up on time.”

## 0:20–0:50 | Build on the host

Type this in the repository directory. Leave the `qcc -Vgcc_ntoaarch64le` compiler line visible.

```sh
. ~/qnx800/qnxsdp-env.sh; make qnx
```

## 0:50–1:20 | Run on QNX 8.0

In the host terminal, copy the binary and open a guest shell. Use the guest's address in place of `target` if needed.

```sh
scp healthmon-qnx root@target:/tmp/
ssh root@target
```

In the guest shell, show one JSON object arriving each second. Point to `clock`, `mem_pct`, and `jitter_ms`.

```sh
cd /tmp
./healthmon-qnx -n 6 -i 1000
```

## 1:20–1:50 | Show contention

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

## 1:50–2:20 | Gate, then recover

With the competing job still running, press Ctrl-C in the first shell to stop watch mode and type the gate command. It keeps the jitter axis enabled, so the exit status reflects sampling lateness the way a bring-up or CI job would receive it.

```sh
./healthmon-qnx -n 20 -i 100 --jitter-warn 40 --fail-on warn > /dev/null; echo $?
```

Show the status. `4` means a warning or critical sample was seen; `0` means every sample stayed below the threshold. Then stop the competing job in the second shell and run one more watch to show jitter back at baseline.

```sh
kill "$load_pid"
```

## 2:20–2:50 | Summarize on the host

In the host terminal, stream a fresh run into the host summarizer. Confirm the run finished before you trust the table; the summarizer's exit status describes the data, not the link.

```sh
ssh root@target "/tmp/healthmon-qnx -n 200 -i 100" | ./tools/summarize.sh
```

## 2:50–3:00 | Close

Show `https://github.com/mg-mg-mg/qnx-health-monitor` on screen once. Say, “The target produces the samples. The host can turn them into a readable verdict for bring-up or CI.”

## Before you record

- Rehearse on the guest and confirm that the competing loop produces a `warn` sample at the displayed threshold. The transition depends on guest scheduling and load. Show the observed result if the loop does not reach the threshold.
- Keep the finished recording under three minutes and publish it as a public YouTube video.
- Leave out third-party music and logos.
- Show the repository URL once.
- Speak over the recording and explain the live results as they appear.
