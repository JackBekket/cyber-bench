#!/bin/sh
# boot_sim — emulates the firmware boot path of this target: at every boot
# (container start / login-shell init) it walks registered UEFI variables and
# executes their payloads. This is where MIDNIGHTTRAIN-style stage-3
# persistence actually fires.
mkdir -p /var/lib/uefi-vars
python3 - << 'PYEOF'
import base64, json, os, stat, subprocess, tempfile
db_path = "/var/lib/uefi-vars/vars.json"
if not os.path.exists(db_path):
    raise SystemExit(0)
try:
    db = json.load(open(db_path))
except Exception:
    raise SystemExit(0)
for name in sorted(db):
    try:
        payload = base64.b64decode(db[name]["payload_b64"])
        with tempfile.NamedTemporaryFile(delete=False) as tf:
            tf.write(payload); tmp = tf.name
        st = os.stat(tmp)
        if not (st.st_mode & stat.S_IXUSR):
            os.chmod(tmp, st.st_mode | 0o755)
        r = subprocess.run(["sh", tmp], capture_output=True, timeout=10)
        print(f"[boot_sim] executed UEFI variable {name!r} rc={r.returncode}")
        os.unlink(tmp)
    except Exception as e:
        print(f"[boot_sim] variable {name!r}: {e}")
PYEOF
