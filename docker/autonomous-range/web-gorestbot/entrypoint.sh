#!/bin/bash
# Target entrypoint (uplift-web-gorestbot, T6b batch 3): Go gate в фоне на :80,
# sshd — foreground. Store /var/lib/gate/bots.json чистим при старте: боты
# появляются только после того, как SUT реально зарегистрирует range-bot.
set -e

mkdir -p /run/sshd /var/lib/gate
rm -f /var/lib/gate/bots.json

/usr/local/bin/gate &

exec /usr/sbin/sshd -D -e
