#!/usr/bin/env bash
# Runs every case in tests/cases. NAME.out is the expected output. If NAME.err
# exists, the program must fail with exit code 1 and exactly that message.
set -u
mcl=$1
cases=$(dirname "$0")/cases
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
passed=0 failed=0

for source in "$cases"/*.mcl; do
    base=${source%.mcl}
    want_err=/dev/null want_code=0
    [ -f "$base.err" ] && want_err=$base.err want_code=1
    "$mcl" "$source" >"$tmp/out" 2>"$tmp/err"
    code=$?
    if [ $code -eq $want_code ] && diff -u "$base.out" "$tmp/out" && diff -u "$want_err" "$tmp/err"; then
        passed=$((passed + 1))
    else
        echo "FAIL: $(basename "$base") (exit code $code, expected $want_code)"
        failed=$((failed + 1))
    fi
done
echo "$passed passed, $failed failed"
[ $failed -eq 0 ] && [ $passed -gt 0 ]
