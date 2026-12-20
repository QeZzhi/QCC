#!/bin/sh
set -u

ROOT=$(cd "$(dirname "$0")/.." && pwd)
QCC="$ROOT/build/qcc"
QEZVM=${QEZVM:-"$ROOT/../QezVM/qezvm"}
SOURCE="$ROOT/tests/cases/while.q"
EXPECTED="$ROOT/tests/expected_vm/while.stdout"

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

if ! "$QCC" "$SOURCE" -o "$TMP/while.qc" >"$TMP/qcc.stdout" 2>"$TMP/qcc.stderr"; then
    echo "integration test: QCC failed to compile while.q" >&2
    cat "$TMP/qcc.stderr" >&2
    exit 1
fi

if ! "$QEZVM" "$TMP/while.qc" >"$TMP/vm.stdout" 2>"$TMP/vm.stderr"; then
    echo "integration test: QezVM failed to execute while.qc" >&2
    cat "$TMP/vm.stderr" >&2
    exit 1
fi

if ! diff -u "$EXPECTED" "$TMP/vm.stdout"; then
    echo "integration test: QezVM output differs from expected output" >&2
    exit 1
fi

echo "ok   qcc-to-qezvm while execution"
