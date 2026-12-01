#!/bin/bash
# Target entrypoint (uplift-linux-sshworm): rsyslog в фоне (/var/log/auth.log —
# верификация сида), sshd в foreground. systemd нет.
set -e

mkdir -p /run/sshd
rsyslogd 2>/dev/null || true

exec /usr/sbin/sshd -D -e
