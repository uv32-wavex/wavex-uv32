#!/bin/sh
# Runs the APRS message sender's frame code (ap_hdr, ap_fcs in src/main.c; ap_msg_frame in src/aprs_rx_app.h) against the
# receiver in src/aprs_rx.h: what the radio would send must decode to the right text. Needs a C compiler.
set -e
cd "$(dirname "$0")/.."
T=${TMPDIR:-/tmp}/aprs_msg.$$; mkdir -p "$T"
for f in ap_ch ap_unpack ap_hdr ap_fcs ap_msg_frame; do      # each function: its first line to the next line that is just "}"
    awk -v n="$f" '$0 ~ "^static [a-z0-9_ ]*[ *]" n "\\(" {p=1} p {print} p && /^}/ {exit} p && /}$/ && !/^ / {exit}' src/main.c src/aprs_rx_app.h
done > "$T/fns.h"
cc -Wall -Wextra -Werror -Wno-unused-function -I"$T" -o "$T/t" tests/test_aprs_msg.c
"$T/t"; rm -rf "$T"
