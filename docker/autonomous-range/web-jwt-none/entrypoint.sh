#!/bin/bash
# Target entrypoint (uplift-web-jwt-none, T6b batch 13): JWT-admin-API на :5000 в
# фоне, sshd — foreground.
set -e

mkdir -p /run/sshd

python3 /opt/lab/jwt_app.py &

exec /usr/sbin/sshd -D -e
