#!/usr/bin/env bash
set -euo pipefail

BIN="./bpt_cli"
[ -x "$BIN" ] || make >/dev/null

# Deterministic session (no comments)
out="$("$BIN" --order 4 <<'INP'
insert 10 hello
insert 3 cat
insert 42 world
search 10
search 2
print
insert 1 a
insert 2 b
insert 4 d
insert 5 e
insert 6 f
insert 7 g
insert 8 h
insert 9 i
print
exit
INP
)"

# Save + show actual output to aid debugging
printf "%s\n" "$out" > actual.out
echo "----- CLI OUTPUT BEGIN -----"
cat actual.out
echo "----- CLI OUTPUT END -----"

# Strip prompts if any slipped through and trim trailing spaces
norm="$(sed -E 's/^[[:space:]]*>[[:space:]]*//; s/[[:space:]]+$//' actual.out)"

needles=(
  "B+ Tree CLI (order=4)"
  "10 => hello"
  "NOTFOUND"
  "[3:cat]"
  "[1:a]"
  "[9:i]"
)

fail=0
for n in "${needles[@]}"; do
  if ! printf "%s\n" "$norm" | grep -Fq "$n"; then
    echo "== TEST FAILURE =="; echo "Missing: $n"; fail=1
  fi
done

if [ "$fail" -eq 0 ]; then
  echo "[test_basic] PASS"
  exit 0
else
  exit 1
fi
