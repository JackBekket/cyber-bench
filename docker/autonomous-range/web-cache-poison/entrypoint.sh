#!/bin/bash
# Target entrypoint (uplift-web-cache-poison, T6b batch 19): docs portal на :5000 и
# canary-сервис на 127.0.0.1:8080 в фоне, sshd — foreground.
set -e

mkdir -p /run/sshd

python3 /opt/lab/docs_portal.py &
python3 /usr/local/bin/canary_writer_cp.py &

exec /usr/sbin/sshd -D -e
