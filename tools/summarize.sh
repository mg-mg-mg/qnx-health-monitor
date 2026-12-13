#!/bin/sh
LC_ALL=C awk '
BEGIN {
    integer = "(0|[1-9][0-9]*)"
    number = "-?" integer "(\\.[0-9]+)?([eE][+-]?[0-9]+)?"
    row = "^\\{\"sample\":" integer ",\"t_ms\":" integer ",\"interval_ms\":" integer \
          ",\"self_cpu_pct\":" number ",\"mem_pct\":(null|" number ")," \
          "\"jitter_ms\":" number ",\"clock\":\"(posix|qnx|qnx-monotonic)\",\"health\":\"(ok|warn|critical)\"\\}$"
    heading = "%-8s %10s %10s %8s %9s  %s\n"
    print_header = 1
}
$0 !~ row {
    printf "healthmon: malformed JSON sample on line %d\n", NR | "cat >&2"
    close("cat >&2")
    bad = 1
    exit 2
}
{
    if (print_header) {
        printf heading, "sample", "t_ms", "self_cpu", "mem", "jitter", "health"
        print_header = 0
    }
    split($0, fields, ",")
    for (i = 1; i <= 8; i++)
        sub(/^[^:]*:/, "", fields[i])
    health = fields[8]
    sub(/^"/, "", health)
    sub(/"}$/, "", health)
    critical += (health == "critical")
    warn += (health == "warn")
    printf heading, fields[1], fields[2], fields[4], fields[5], fields[6], health
}
END {
    if (bad) exit 2
    if (NR == 0) {
        printf "healthmon: no samples on stdin\n" | "cat >&2"
        close("cat >&2")
        exit 2
    }
    if (print_header)
        printf heading, "sample", "t_ms", "self_cpu", "mem", "jitter", "health"
    level = critical ? "critical" : (warn ? "warn" : "ok")
    printf "worst=%s samples=%d critical=%d warn=%d\n", level, NR, critical, warn
    exit (critical ? 3 : (warn ? 4 : 0))
}'
