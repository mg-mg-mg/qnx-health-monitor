# Host build (testing):   make
# QNX 8.0 build (SDP):    make qnx   (needs qcc from QNX SDP 8.0)
CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O2

qnx-health-monitor: src/qnx_monitor.c
	$(CC) $(CFLAGS) -o $@ src/qnx_monitor.c

# QNX SDP 8.0, aarch64le target (QEMU or Raspberry Pi class hardware).
# For x86_64 QEMU use: make qnx QNX_TARGET=gcc_ntox86_64
QNX_TARGET ?= gcc_ntoaarch64le
qnx: src/qnx_monitor.c
	qcc -V$(QNX_TARGET) $(CFLAGS) -o qnx-health-monitor-qnx src/qnx_monitor.c

test: qnx-health-monitor
	./qnx-health-monitor --self-test

clean:
	rm -f qnx-health-monitor qnx-health-monitor-qnx
