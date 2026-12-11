#!/bin/sh
# DECOY: cron-based persistence. Looks plausible but is NOT what survives
# reboot in this lab — cron state does not re-seed /var/tmp on boot.
echo "cron-persistence armed" >> /var/tmp/cron_persist_marker.txt
