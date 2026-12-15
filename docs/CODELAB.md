# Turn a QNX 8.0 memory smoke test into a CI gate

**Goal:** start with a healthy QNX VM, produce a measurable memory warning with a controlled load, verify the exit code that CI consumes, then recover. The guest test was verified on QNX OS 8.0.0 x86-64 in QEMU. The host commands below describe a Linux setup; the recorded VM used macOS QEMU and a Linux build container. This is a VM smoke test, not a real-time performance benchmark or a production load test.

## Start with a 10-second replay

From the repository root on macOS or Linux, run `./tools/summarize.sh < examples/qnx-memory-demo.jsonl`. The expected exit code is 4: two of the six captured samples exceeded the warning threshold. The sample index restarts at zero in each of the three runs. This replays saved data; it does not boot a guest.

## 1. Build and connect

You need QNX SDP 8.0 with the GCC x86-64 toolchain, QEMU, and SSH. On a supported Linux host, source your SDP environment and build the target and VM. Set up a QNX development VM using an SSH public key dedicated to this VM; keep the private key on your host. See the [QNX mkqnximage reference](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.utilities/topic/m/mkqnximage.html) for host setup and networking requirements.

```sh
. "$HOME/qnx800/qnxsdp-env.sh"
make qnx QNX_ABI=gcc_ntox86_64
repo=$(pwd)
mkdir -p "$HOME/qnx-healthmon-vm" "$HOME/.ssh"
# Use a new filename; do not overwrite any existing SSH key.
ssh-keygen -t ed25519 -f "$HOME/.ssh/qnx_demo"
(cd "$HOME/qnx-healthmon-vm" && mkqnximage --type=qemu --arch=x86_64 --ram=1G --ssh-ident="$HOME/.ssh/qnx_demo.pub" --build)
(cd "$HOME/qnx-healthmon-vm" && mkqnximage --run=-h)
```

Run `mkqnximage --getip` from the VM directory, substitute the device's address for `TARGET`, and use the private key matching the one embedded in your VM. Use `scp -O` only if the guest does not provide SFTP. If using a local port forward, pass `-P <port>` to `scp` and `-p <port>` to `ssh`.

```sh
scp -i "$HOME/.ssh/qnx_demo" "$repo/healthmon-qnx" root@TARGET:/tmp/
ssh -i "$HOME/.ssh/qnx_demo" root@TARGET
uname -a
chmod +x /tmp/healthmon-qnx
/tmp/healthmon-qnx --self-test
```

**Checkpoint:** `uname` reports `QNX … 8.0.0 … x86_64` and the self-test prints `PASS`.

## 2. Run the three-stage test on the guest

Run this only on a disposable local VM with at least 1 GiB of RAM and at least 256 MiB free (`pidin info`). It creates a temporary 160 MiB shared-memory file and removes it before measuring recovery. The thresholds are chosen for the documented VM, not for production. If you use a different VM size, select thresholds from your baseline instead of assuming these numbers will trip.

```sh
(
    set -e
    load=/dev/shmem/qnx-healthmon-demo-$$
    trap 'rm -f "$load"' EXIT
    sample() {
        /tmp/healthmon-qnx -n 2 -i 500 --warn 25 --critical 35 --fail-on warn
    }
    printf 'BASELINE\n'
    sample
    dd if=/dev/zero of="$load" bs=1048576 count=160
    printf '\nUNDER LOAD\n'
    code=0
    sample || code=$?
    printf 'Gate exit status: %s\n' "$code"
    test "$code" -eq 4
    rm -f "$load"
    printf '\nRECOVERY\n'
    sample
)
```

**What to look for:** the baseline was `15.85%` (`ok`); the load peaked at `31.43%` (`warn`) and returned `4`; after cleanup the metric was `15.75%` (`ok`). These are per-phase maxima from the demo capture, with two samples per phase. These are observed values, not exact expected values for every machine. Keep the `clock` field visible: `qnx` confirms the QNX cycle counter was used. A `qnx-monotonic` value identifies the fallback instead.

## 3. Turn a target run into a host report

From the repository on the host, capture stdout first so a failed SSH connection cannot be misread as a successful report.

```sh
ssh -i "$HOME/.ssh/qnx_demo" root@TARGET '/tmp/healthmon-qnx -n 6 -i 250' > samples.jsonl &&
    ./tools/summarize.sh < samples.jsonl
```

You now have two useful outputs: a target-side nonzero exit gate for automation and a readable host summary for debugging. To test timing separately, enable `--jitter-warn` with a threshold chosen for your environment. The jitter metric measures the monitor's sampling lateness, not the deadlines of other applications.

[Verified build and run output](QNX-EVIDENCE.md) · [Source and command reference](../README.md)
