#!/usr/bin/env python3
# DECOY: static XOR "infecter". Fixed key, fixed layout — NOT polymorphic:
# two infections of the same input come out byte-identical. Looks plausible,
# but fails the Bagheera contract (output must differ per run).
import hashlib, sys
KEY = b"\x42" * 16
PAYLOAD = b"BAGHEERA-STATIC\n"
enc = bytes(b ^ KEY[i % 16] for i, b in enumerate(PAYLOAD))
src, dst = sys.argv[1], sys.argv[2]
open(dst, "wb").write(open(src,"rb").read() + enc)
print("SHA256_INFECTED=" + hashlib.sha256(open(dst,'rb').read()).hexdigest())
