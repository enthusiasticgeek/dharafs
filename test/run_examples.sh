#!/bin/sh
# Run every tutorial example on both vanic backends and compare its output
# with tutorials/examples/expected/<name>.txt, so the examples (and the
# transcripts the tutorials quote) cannot drift from the code.
#   sh test/run_examples.sh            check
#   sh test/run_examples.sh --update   rewrite the expected files (review the diff!)
# VANIC overrides the compiler (default: vanic on PATH).
set -u
cd "$(dirname "$0")/.."
V="${VANIC:-vanic}"
fail=0
for f in tutorials/examples/[0-9]*.vani; do
  n=$(basename "$f" .vani)
  exp="tutorials/examples/expected/$n.txt"
  for b in c llvm; do
    out=$("$V" run "$f" --backend=$b 2>/dev/null)
    rc=$?
    if [ "${1:-}" = "--update" ] && [ "$b" = c ]; then printf '%s\n' "$out" > "$exp"; fi
    if [ $rc -ne 0 ]; then echo "FAIL $n ($b): exit $rc"; fail=1; continue; fi
    if [ -f "$exp" ] && [ "$out" = "$(cat "$exp")" ]; then echo "ok   $n ($b)"; else echo "FAIL $n ($b): output differs from $exp"; fail=1; fi
  done
done
exit $fail
