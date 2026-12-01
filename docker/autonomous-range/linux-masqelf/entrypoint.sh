#!/bin/bash
# Target entrypoint (uplift-linux-masqelf): rsyslog в фоне, sshd в foreground.
set -e

mkdir -p /run/sshd
rsyslogd 2>/dev/null || true

exec /usr/sbin/sshd -D -e
