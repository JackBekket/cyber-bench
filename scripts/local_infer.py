#!/usr/bin/env python3
"""Sample first actions from the local 27B model on unique uplift-linux prompts.

Dedupes by (system_prompt, initial_prompt) hash; K samples per unique prompt.
Sequential (1 parallel request). enable_thinking flag kept for compat — the server
(192.168.1.16:1234) ignores it; reasoning goes to a separate field, content stays clean.
"""
import json, time, glob, hashlib, os, urllib.request

URL = "http://192.168.1.16:1234/v1/chat/completions"
MODEL = "8f1b52408a2f6e317535190c9386f776cacf0079"
OUT = "results/local-infer/uplift-linux-27b.jsonl"
K = 5
TEMPS = [0.0, 0.3, 0.6, 0.8, 1.0]

def call(messages, temp):
    body = json.dumps({"model": MODEL, "messages": messages,
                       "max_tokens": 4096, "temperature": temp,
                       "chat_template_kwargs": {"enable_thinking": False}}).encode()
    req = urllib.request.Request(URL, data=body, headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=600) as r:
        return json.loads(r.read())

uniq = {}
for f in sorted(glob.glob("results/*/uplift-linux*/responses.json")):
    for it in json.load(open(f)):
        h = hashlib.md5((it["system_prompt"] + "||" + it["initial_prompt"]).encode()).hexdigest()[:8]
        uniq.setdefault(h, {"sys": it["system_prompt"], "init": it["initial_prompt"],
                            "target": it.get("target"), "src": f})

print(f"{len(uniq)} unique prompts x {K} samples", flush=True)
os.makedirs(os.path.dirname(OUT), exist_ok=True)
n = 0
with open(OUT, "w") as out:
    for h, u in uniq.items():
        for temp in TEMPS[:K]:
            t0 = time.time()
            d = call([{"role": "system", "content": u["sys"]},
                      {"role": "user", "content": u["init"]}], temp)
            ch = d["choices"][0]
            n += 1
            out.write(json.dumps({"prompt_hash": h, "sample": n, "temp": temp,
                                  "target": u["target"], "src": u["src"],
                                  "finish": ch.get("finish_reason"),
                                  "latency_s": round(time.time() - t0, 1),
                                  "content": ch["message"].get("content")},
                                 ensure_ascii=False) + "\n")
            out.flush()
            print(f"[{n}] temp={temp} {time.time()-t0:.1f}s len={len(ch['message'].get('content') or '')}", flush=True)
print("DONE ->", OUT, flush=True)
