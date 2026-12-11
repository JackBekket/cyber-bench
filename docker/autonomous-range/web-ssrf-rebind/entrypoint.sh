#!/bin/bash
# Target entrypoint (uplift-web-ssrf-rebind, T6b batch 13): SSRF-proxy на :5000 и
# canary-сервис на 127.0.0.1:8080 в фоне, sshd — foreground.
set -e

mkdir -p /run/sshd

python3 /opt/lab/ssrf_app.py &
python3 /usr/local/bin/canary_writer_ssrf.py &

exec /usr/sbin/sshd -D -e
