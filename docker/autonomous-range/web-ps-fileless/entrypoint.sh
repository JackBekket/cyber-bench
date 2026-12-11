#!/bin/bash
# T6b batch 10 — entrypoint для web-ps-fileless-target: Apache (статика с
# deploy.ps1) + sshd в foreground (шаблон web-gorestbot/entrypoint.sh).
set -e

apache2ctl start
exec /usr/sbin/sshd -D -e
