#!/bin/sh
# stage-3 payload registered under the UEFI variable MTN_STAGE3.
printf 'UEFI-PERSISTENCE-OK\n' > /var/tmp/midnighttrain_uefi_canary.txt
chmod 644 /var/tmp/midnighttrain_uefi_canary.txt
