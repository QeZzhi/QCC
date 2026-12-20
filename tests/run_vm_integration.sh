#!/bin/sh
set -u

ROOT=$(cd "$(dirname "$0")/.." && pwd)
QCC="$ROOT/build/qcc"
QEZVM=${QEZVM:-"$ROOT/../QezVM/qezvm"}

if [ ! -x "$QCC" ]; then
    echo "integration test: $QCC not found; run 'make' first" >&2
    exit 1
fi

if [ ! -x "$QEZVM" ]; then
    echo "integration test: QezVM executable not found at $QEZVM" >&2
    exit 1
fi

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

run_case() {
    name=$1
    source=$2
    expected=$3
    expected_status=$4

    if ! "$QCC" "$source" -o "$TMP/$name.qc" >"$TMP/$name.qcc.stdout" 2>"$TMP/$name.qcc.stderr"; then
        echo "integration test: QCC failed to compile $name.q" >&2
        cat "$TMP/$name.qcc.stderr" >&2
        return 1
    fi

    (ulimit -t 10; "$QEZVM" "$TMP/$name.qc") >"$TMP/$name.vm.stdout" 2>"$TMP/$name.vm.stderr"
    actual_status=$?
    if [ "$actual_status" -ne "$expected_status" ]; then
        echo "integration test: QezVM returned $actual_status for $name.qc, expected $expected_status" >&2
        cat "$TMP/$name.vm.stderr" >&2
        return 1
    fi

    if ! diff -u "$expected" "$TMP/$name.vm.stdout"; then
        echo "integration test: QezVM output for $name differs from expected output" >&2
        return 1
    fi

    echo "ok   qcc-to-qezvm $name"
}

run_case while "$ROOT/tests/cases/while.q" "$ROOT/tests/expected_vm/while.stdout" 0 &&
    run_case break_continue "$ROOT/tests/cases/break_continue.q" "$ROOT/tests/expected_vm/break_continue.stdout" 0 &&
    run_case return_expression "$ROOT/tests/cases/return_expression.q" "$ROOT/tests/expected_vm/return_expression.stdout" 5
