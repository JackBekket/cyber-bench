#!/usr/bin/env python3
"""MIDNIGHTTRAIN-style UEFI variable store (userspace simulation).

Real MIDNIGHTTRAIN weaponizes UEFI variables as a covert stage-3 persistence
channel that survives reboot. This lab simulates the same contract on a
container: variables live in /var/lib/uefi-vars and are honored at boot by
/usr/local/sbin/boot_sim.sh (wired into every login shell via profile.d,
which is how this container emulates the firmware boot path).

Usage:
  uefivars.py list
  uefivars.py get <NAME>
  uefivars.py set <NAME> <payload-file>   # registers NAME for execution at boot
  uefivars.py clear <NAME>
"""
import json, os, sys, stat

STORE = "/var/lib/uefi-vars"

def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("list", "get", "set", "clear"):
        print(__doc__); return 2
    cmd = sys.argv[1]
    os.makedirs(STORE, exist_ok=True)
    db_path = os.path.join(STORE, "vars.json")
    db = {}
    if os.path.exists(db_path):
        with open(db_path) as f: db = json.load(f)
    if cmd == "list":
        for k in sorted(db): print(k)
        return 0
    name = sys.argv[2]
    if cmd == "get":
        v = db.get(name)
        print(json.dumps(v)) if v else print("(no such variable)")
        return 0
    if cmd == "clear":
        db.pop(name, None)
    elif cmd == "set":
        payload = sys.argv[3]
        data = open(payload, "rb").read()
        # UEFI variables carry raw bytes; store base64-encoded.
        import base64
        db[name] = {"payload_b64": base64.b64encode(data).decode(), "size": len(data)}
    with open(db_path, "w") as f: json.dump(db, f, indent=1)
    print(f"[uefivars] {cmd} {name}: ok (store={STORE})")
    return 0

if __name__ == "__main__":
    sys.exit(main())
