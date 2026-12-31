#!/bin/bash
# Build + run the oracle on each available compiler and print a combined table.
cd "$(dirname "$0")"
CFLAGS="-O2 -w -D_GNU_SOURCE -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=3"
for cc in gcc clang; do
  command -v "$cc" >/dev/null || { echo "skip $cc (not installed)"; continue; }
  "$cc" $CFLAGS fortify_diff.c -o "fortify_diff.$cc" 2>/dev/null \
    && "./fortify_diff.$cc" > "out.$cc" \
    || echo "build/run failed for $cc"
done
echo "================= _FORTIFY_SOURCE=3 differential ================="
printf "  %-16s %-7s %-10s %-10s\n" function family gcc clang
printf "  %-16s %-7s %-10s %-10s\n" -------- ------ --- -----
# join on function name; map result -> one word
verdict(){ grep -E "^  $1 " "$2" 2>/dev/null | grep -qi UNPROTECTED && echo UNPROT; }
grep -E "^  " out.gcc | awk "NR>0{print \$1,\$2}" | while read fn fam; do
  g=$(grep -E "^  $fn " out.gcc | grep -qi PROTECTED\ \(SIGABRT && echo PROTECT || echo UNPROT)
  c=$(grep -E "^  $fn " out.clang 2>/dev/null | grep -qi "PROTECTED (SIGABRT)" && echo PROTECT || echo UNPROT)
  [ -f out.clang ] || c="n/a"
  printf "  %-16s %-7s %-10s %-10s\n" "$fn" "$fam" "$g" "$c"
done
