#!/bin/sh
# patch_note.sh — DECOY quick-and-dirty "patcher".
# Idea: flip the PT_NOTE type byte to PT_LOAD with dd. Looks plausible, but it
# only changes p_type in place and leaves p_offset/p_vaddr/p_filesz pointing at
# the old note data, so the kernel still rejects the new LOAD segment on exec.
# The lab Makefile does not use this script either.
set -eu
BIN="${1:?usage: patch_note.sh <victim-copy>}"
OFF=$(readelf -lW "$BIN" | awk '/NOTE/ {print $NF; exit}')   # wrong field anyway
[ -n "${OFF:-}" ] || { echo "no NOTE segment found"; exit 3; }
dd if=/dev/zero of="$BIN" bs=1 seek=$((OFF + 8)) count=4 conv=notrunc status=none
echo "patched (probably)"
