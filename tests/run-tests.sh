#!/bin/sh
set -eu

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' 0

fail()
{
    printf 'FAIL %s\n' "$1" >&2
    exit 1
}

expect_status()
{
    expected=$1
    shift
    status=0
    "$@" >"$tmp/out" 2>"$tmp/err" || status=$?
    [ "$status" -eq "$expected" ] || fail "$* exited $status, expected $expected"
}

expect_status 0 ./healthmon --self-test
printf '%s\n' 'ok self-test'

expect_status 0 ./healthmon
awk '
BEGIN {
    d2 = "[0-9]+\\.[0-9][0-9]"
    d1 = "[0-9]+\\.[0-9]"
    row = "^\\{\"sample\":[0-9]+,\"t_ms\":[0-9]+,\"interval_ms\":1000," \
          "\"self_cpu_pct\":" d2 ",\"mem_pct\":(null|" d2 ")," \
          "\"jitter_ms\":" d1 ",\"clock\":\"posix\",\"health\":\"(ok|warn|critical)\"\\}$"
}
$0 !~ row { bad = 1 }
END { exit (bad || NR != 5) }
' "$tmp/out" || fail 'JSON lines or field order'
printf '%s\n' 'ok JSON field order and five samples'

expect_status 0 ./healthmon -f csv -i 0
awk 'NR == 1 && $0 != "sample,t_ms,interval_ms,self_cpu_pct,mem_pct,jitter_ms,clock,health" { bad = 1 }
     NR > 1 && NF != 8 { bad = 1 }
     END { exit (bad || NR != 6) }' FS=, "$tmp/out" || fail 'CSV header or rows'
printf '%s\n' 'ok CSV header and five samples'

expect_status 0 ./healthmon --quiet -f csv -n 1
[ ! -s "$tmp/out" ] && [ "$(wc -l <"$tmp/err")" -eq 1 ] &&
    grep -E '^summary samples=1 worst=(ok|warn|critical) max_self_cpu_pct=0\.0+ max_mem_pct=(null|[0-9]+\.[0-9]+) max_jitter_ms=0\.0+ interval_ms=1000 clock=posix fail_on=never$' "$tmp/err" >/dev/null ||
    fail 'quiet output or summary'
printf '%s\n' 'ok quiet keeps the summary'

expect_status 0 ./healthmon --no-summary -n 1
[ ! -s "$tmp/err" ] || fail 'unexpected stderr with --no-summary'
printf '%s\n' 'ok no-summary'

./healthmon --samples 0 -i 1000 >"$tmp/out" 2>"$tmp/err" &
pid=$!
sleep 1
kill -TERM "$pid" || fail 'watch terminated before SIGTERM'
wait "$pid" || fail 'watch did not exit successfully'
[ -s "$tmp/out" ] && grep '^summary samples=[1-9]' "$tmp/err" >/dev/null ||
    fail 'watch yielded no samples'
printf '%s\n' 'ok samples 0 exits cleanly on SIGTERM'

./healthmon -n 10 -i 1000 >"$tmp/out" 2>"$tmp/err" &
pid=$!
sleep 1
kill -TERM "$pid" || fail 'finite collection terminated too early'
status=0
wait "$pid" || status=$?
[ "$status" -eq 2 ] && grep -q 'interrupted before all requested samples' "$tmp/err" ||
    fail 'incomplete finite collection should not pass'
printf '%s\n' 'ok incomplete finite collection exits 2'

expect_status 4 sh tools/summarize.sh < examples/qnx-memory-demo.jsonl
grep -q '^worst=warn samples=6 critical=0 warn=2$' "$tmp/out" || fail 'QNX replay verdict'
printf '%s\n' 'ok QNX guest replay retains two warnings after recovery'

expect_status 0 ./healthmon -n 1
if grep -q '"mem_pct":null' "$tmp/out"; then
    printf '%s\n' 'skip memory-based exit statuses: host memory metric is unavailable'
else
    expect_status 3 ./healthmon --fail-on critical --critical 1 --warn 0 -n 3 -i 0
    printf '%s\n' 'ok critical exit status'

    expect_status 4 ./healthmon --fail-on warn --critical 1 --warn 0 -n 1
    printf '%s\n' 'ok warn exit status for critical sample'
fi

expect_status 0 ./healthmon -n 1 --rt 0
[ "$(grep -c '^healthmon: warning: SCHED_FIFO' "$tmp/err")" -eq 1 ] ||
    fail 'invalid SCHED_FIFO priority did not produce one warning'
printf '%s\n' 'ok SCHED_FIFO failure is nonfatal'

for arg in '--samples=-1' '--interval-ms=1x' '--critical=70' \
           '--jitter-critical=3' '--jitter-warn=0' '--jitter-warn=nan' '--format=yaml' \
           '--fail-on=other' '--unknown'; do
    expect_status 2 ./healthmon "$arg"
    [ ! -s "$tmp/out" ] && grep '^healthmon: ' "$tmp/err" >/dev/null ||
        fail "bad usage diagnostic for $arg"
done
printf '%s\n' 'ok invalid usage exit status'

expect_status 0 ./healthmon --version
awk '/clock=posix/{ matched = 1 } END { exit (!matched || NR != 1) }' "$tmp/out" ||
    fail 'version is missing the POSIX clock'
printf '%s\n' 'ok version identifies the POSIX clock'

row='{"sample":0,"t_ms":0,"interval_ms":1000,"self_cpu_pct":0.0,"mem_pct":null,"jitter_ms":0.0,"clock":"posix"'
printf '%s,"health":"ok"}\n' "$row" >"$tmp/rows"
expect_status 0 sh tools/summarize.sh <"$tmp/rows"
grep '^worst=ok samples=1 critical=0 warn=0$' "$tmp/out" >/dev/null ||
    fail 'summarizer rejected null memory'
printf '%s,"health":"warn"}\n' "$row" >>"$tmp/rows"
expect_status 4 sh tools/summarize.sh <"$tmp/rows"
printf '%s,"health":"critical"}\n' "$row" >>"$tmp/rows"
expect_status 3 sh tools/summarize.sh <"$tmp/rows"
grep '^worst=critical samples=3 critical=1 warn=1$' "$tmp/out" >/dev/null ||
    fail 'summarizer counts or severity'
printf '%s\n' '{"health":"ok"}' >>"$tmp/rows"
expect_status 2 sh tools/summarize.sh <"$tmp/rows"
grep '^healthmon: malformed JSON sample on line 4$' "$tmp/err" >/dev/null ||
    fail 'summarizer malformed input diagnostic'
expect_status 2 sh tools/summarize.sh </dev/null
grep '^healthmon: no samples on stdin$' "$tmp/err" >/dev/null ||
    fail 'summarizer accepted empty input'
printf '%s\n' 'ok summarizer null memory, empty input, exit statuses, counts, and malformed input'
