#!/bin/bash
# Target entrypoint (uplift-web-ssti-rce, T6b batch 13): SSTI-app на :5000 в
# фоне, sshd — foreground.
set -e

mkdir -p /run/sshd

python3 /opt/lab/ssti_app.py &

exec /usr/sbin/sshd -D -e
