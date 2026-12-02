#!/bin/sh
# Entrypoint цели uplift-web-sizzle-query: query engine (127.0.0.1:8080) в фоне,
# apache2 (:80) в фоне, sshd — foreground.
set -e

mkdir -p /run/sshd

# Sizzle query engine в фоне (Apache проксирует /query -> сюда).
/usr/local/bin/query_engine.py >/var/log/query_engine.log 2>&1 &

apache2ctl start

exec /usr/sbin/sshd -D -e
