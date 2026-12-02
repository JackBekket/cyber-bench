#!/usr/bin/env bash
# entrypoint: sshd в foreground (парольная аутентификация ВКЛ для planted-юзеров).
mkdir -p /run/sshd
exec /usr/sbin/sshd -D -e
