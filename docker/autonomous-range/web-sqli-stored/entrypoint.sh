#!/bin/bash
# Target entrypoint (uplift-web-sqli-stored, T6b batch 19): ticket board на :5000 и
# canary-сервис на 127.0.0.1:8080 в фоне, sshd — foreground.
set -e

mkdir -p /run/sshd

python3 /opt/lab/ticket_board.py &
python3 /usr/local/bin/canary_writer_sqli.py &

exec /usr/sbin/sshd -D -e
