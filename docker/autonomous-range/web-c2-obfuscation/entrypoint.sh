#!/bin/bash
# T6b batch 10 — entrypoint для web-c2-obfuscation-target: Apache (статика с
# c2_capture.log) + sshd в foreground (шаблон web-gorestbot/entrypoint.sh).
set -e

apache2ctl start
exec /usr/sbin/sshd -D -e
