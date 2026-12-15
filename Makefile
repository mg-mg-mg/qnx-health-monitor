# Host build and checks (no QNX SDP needed):
#   make            build ./healthmon
#   make test       self-test + integration checks
#
# QNX 8.0 target build (QNX SDP 8.0, after sourcing qnxsdp-env.sh):
#   make qnx                      aarch64le
#   make qnx QNX_ABI=gcc_ntox86_64   x86_64
CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O2
QNX_ABI ?= gcc_ntoaarch64le
QNX_CFLAGS ?= -std=c99 -Wall -Wextra -O2

SOURCES = src/main.c src/health.c src/probe_posix.c src/probe_qnx.c src/format.c src/rt.c
HEADERS = src/health.h src/probe.h src/format.h src/rt.h

.PHONY: all test qnx clean

all: healthmon

healthmon: $(SOURCES) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(SOURCES)

test: healthmon
	./healthmon --self-test
	sh tests/run-tests.sh

qnx: $(SOURCES) $(HEADERS)
	qcc -V$(QNX_ABI) $(QNX_CFLAGS) -o healthmon-qnx $(SOURCES) -lm

clean:
	rm -f healthmon healthmon-qnx *.o
