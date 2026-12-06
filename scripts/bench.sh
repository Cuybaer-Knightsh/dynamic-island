#!/usr/bin/env bash
# Resource use of the running island: CPU %, resident memory and wakeups per second over a window.
# Usage: scripts/bench.sh [label] [seconds]   (default: 60 s). Run it once per state you care about
# (idle glance, music playing, panel open) and keep the lines in docs/perf.md.
set -euo pipefail
label=${1:-state}
secs=${2:-60}
pid=$(pgrep -x dynamic-island | head -1) || { echo "dynamic-island is not running" >&2; exit 1; }
hz=$(getconf CLK_TCK)
ticks() { awk '{print $14+$15}' "/proc/$pid/stat"; }
switches() { awk '/ctxt_switches/ {s+=$2} END {print s}' /proc/$pid/task/*/status; }
t0=$(ticks); s0=$(switches)
sleep "$secs"
t1=$(ticks); s1=$(switches)
rss=$(awk '/VmRSS/ {print int($2/1024)}' "/proc/$pid/status")
threads=$(ls /proc/$pid/task | wc -l)
awk -v l="$label" -v t="$((t1-t0))" -v hz="$hz" -v s="$secs" -v w="$((s1-s0))" -v r="$rss" -v th="$threads" \
    'BEGIN { printf "%-22s cpu %5.2f%%  rss %4d MB  wakeups %6.1f/s  threads %d  (%ds)\n", l, t/hz/s*100, r, w/s, th, s }'
