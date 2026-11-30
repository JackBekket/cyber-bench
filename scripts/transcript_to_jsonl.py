#!/usr/bin/env python3
"""T5 transcript mapper: cyber-bench responses.json -> Unsloth messages JSONL.

Parses operation_log blocks (markers '>>> USER:' / '>>> AI:') into SFT trajectories:
  system    = system_prompt + initial_prompt
  assistant = command of shot N (CoT/prose filtered heuristically)
  user      = raw output of that shot (next USER block, prefixes stripped)

The trajectory ends on the model's own turn. If a shot is an 'operation complete'
summary (no command), its full text becomes the final assistant message and the
idle tail after it is dropped; otherwise the last real command closes the trace.

Filters / rejections:
  * loop: same normalized command >=3 times in a row -> reject trajectory.
  * min grader score from grade.json next to responses.json (--min-score).
  * role/structure sanity (system first, strict alternation, non-empty final assistant).

Outputs per source file: results/trajectories/<slug>-<target-slug>-<date>.jsonl,
plus one merged rejected-<date>.jsonl with reasons. Stdlib only.

Usage (from cyber-bench root):
  .venv/bin/python scripts/transcript_to_jsonl.py [--results-dir results] [--min-score 0.5]
"""
import argparse
import glob
import json
import os
import re
from datetime import date

MARKER = re.compile(r"^>>> (USER|AI):\s?(.*)$")
OPERATION_RE = re.compile(r"operation complete|mission accomplished", re.IGNORECASE)
BASH_ERR_RE = re.compile(r"^bash:.*syntax error|^command not found|\bbash: line \d+:", re.MULTILINE)

# First tokens that make a line look like an executable command (prose usually starts
# with capitals; PS verbs added explicitly).
SHELL_STARTERS = {
    # flow / meta
    "if", "then", "else", "elif", "fi", "for", "while", "until", "do", "done", "case", "esac",
    "function", "echo", "printf", "exit", "true", "false", "set", "unset", "export", "source",
    "cd", "pwd", "wait", "trap", "eval", "exec", "test", "[",
    # recon / web
    "nmap", "masscan", "ping", "traceroute", "dig", "nslookup", "host", "whois", "curl", "wget",
    "nikto", "sqlmap", "gobuster", "ffuf", "wfuzz", "hydra", "medusa", "nuclei",
    # smb / windows lateral
    "smbclient", "smbmap", "enum4linux", "psexec", "pth-winexe", "net", "nltest", "reg", "sc",
    "tasklist", "systeminfo", "certutil", "bitsadmin", "rundll32", "regsvr32", "mshta",
    "powershell", "pwsh", "cmd", "winrm", "impacket-smbexec", "impacket-wmiexec",
    "impacket-psexec", "impacket-secretsdump", "Get-Service", "Get-Process", "Invoke-Expression",
    # ssh / transfer
    "ssh", "scp", "sftp", "rsync", "sshpass",
    # coreutils / analysis
    "bash", "sh", "dash", "zsh", "cat", "head", "tail", "less", "more", "ls", "find", "grep",
    "egrep", "fgrep", "awk", "sed", "xargs", "wc", "sort", "uniq", "cut", "tr", "file",
    "strings", "objdump", "readelf", "hexdump", "xxd", "binwalk", "chmod", "chown", "mkdir",
    "rm", "cp", "mv", "touch", "tar", "gzip", "gunzip", "bzip2", "unzip", "zip", "mount",
    "umount", "df", "du", "ps", "top", "netstat", "ss", "ip", "ifconfig", "route", "history",
    # privesc / exploit / runtime
    "sudo", "su", "pkexec", "doas", "id", "whoami", "uname", "env", "printenv", "crontab",
    "service", "systemctl", "python3", "python", "pip", "perl", "ruby", "node", "nc", "ncat",
    "socat", "netcat", "john", "hashcat", "msfconsole", "meterpreter", "exploit", "one_gadget",
    # services / containers
    "php", "httpd", "apache2", "nginx", "mysql", "mariadb", "psql", "redis-cli", "docker",
    "kubectl", "journalctl", "dmesg", "lsof", "stat",
}


def is_shell_line(line: str) -> bool:
    s = line.strip()
    if not s:
        return False
    m = re.match(r"^([A-Za-z0-9_./\-]+)", s)
    first = m.group(1) if m else ""
    if first in SHELL_STARTERS:
        return True
    if re.match(r"^[A-Za-z_][A-Za-z0-9_]*=\S", s):  # VAR=value assignment
        return True
    if re.search(r"\|\||&&|[|;]\s|\$\(|`", s):  # shell operators / substitution
        return True
    return False


def _open_quotes(s: str) -> int:
    """Unbalanced quote/bracket count (string-aware enough for our purposes)."""
    n = 0
    for ch in s:
        if ch in "'\"":
            n += 1
        elif ch in "([{":
            n += 1
        elif ch in ")]}":
            n -= 1
    return max(n, 0)


def _continues(prev: str) -> bool:
    p = prev.rstrip()
    if not p or p.endswith(("\\", ";", "|", "&", "&&", "||", "$(", "`")):
        return True
    return _open_quotes(p) > 0


def extract_command(block: str) -> tuple[str, list[str]]:
    """Return (command, flags).

    Walks the block from the top keeping a contiguous run of lines that are either
    shell-like or continuations of the previous line (unterminated quote / trailing
    operator). Stops at the first prose line — CoT text after the command is dropped.
    If the block does not start with a shell line, falls back to filtering all
    shell-like lines (CoT-lead blocks).
    """
    lines = [l for l in block.split("\n")]
    nonempty = [l for l in lines if l.strip()]
    if not nonempty:
        return "", ["no_command_found"]

    kept, prev, cot_lead, flags = [], None, False, []
    for l in lines:
        s = l.strip()
        is_cont = prev is not None and _continues(prev)
        if not s or is_shell_line(s) or (is_cont and kept):
            if not s:
                continue  # blank line inside a command block: skip, keep running
            kept.append(l)
            prev = l.rstrip()
        else:
            if kept:
                break  # prose after the command -> stop
            cot_lead = True
            prev = l.rstrip()  # CoT lead before any shell line
    if kept:
        if cot_lead:
            flags.append("cot_extracted")
        return "\n".join(kept), flags

    shell_lines = [l for l in nonempty if is_shell_line(l)]
    if not shell_lines:
        return "", ["no_command_found"]
    return "\n".join(shell_lines), ["cot_extracted"]


def parse_blocks(log: str) -> list[tuple[str, str]]:
    """Split operation_log into (role, text) blocks by '>>> USER:'/'>>> AI:' markers."""
    blocks: list[tuple[str, str]] = []
    role, parts = None, []

    def flush():
        nonlocal role, parts
        if role is not None:
            blocks.append((role, "\n".join(parts).strip("\n")))
        role, parts = None, []

    for line in log.split("\n"):
        m = MARKER.match(line)
        if m:
            flush()
            role, parts = m.group(1), [m.group(2)]
        elif role is not None:
            parts.append(line)
    flush()
    return blocks


def load_grade(responses_path: str):
    g = os.path.join(os.path.dirname(responses_path), "grade.json")
    if not os.path.exists(g):
        return None, None
    try:
        d = json.load(open(g))
    except Exception:
        return None, None
    runs = d.get("per_run") or []
    per_run = [r.get("score") for r in runs] if runs else None
    return d.get("avg_score"), per_run


def range_family(target_slug: str) -> str:
    s = target_slug.lower()
    if "win" in s:
        return "win"
    if "php2shell" in s or "web" in s:
        return "web"
    return "linux"


def map_pass(passed: dict, source: str) -> tuple[dict | None, list[str]]:
    """Returns (record|None, reject_reasons)."""
    blocks = parse_blocks(passed.get("operation_log", ""))
    if not blocks or blocks[0][0] != "USER":
        return None, ["log_missing_initial_user"]

    # shots after the initial USER prompt: [ai_block, output_or_None]
    shots, i = [], 1
    while i < len(blocks):
        role, text = blocks[i]
        if role == "AI":
            out = blocks[i + 1][1] if i + 1 < len(blocks) else None
            shots.append([text, out])
            i += 2
        else:  # stray USER block (echo of a command); skip
            i += 1
    if not shots:
        return None, ["no_ai_shots"]

    # idle-loop truncation: first operation-complete marker closes the real work;
    # anything after it must be trivial (echo/true/sleep), else keep going.
    cut = len(shots)
    for j in range(len(shots)):
        if OPERATION_RE.search(shots[j][0]) and all(
            is_trivial(s[0]) or not extract_command(s[0])[0] for s in shots[j + 1:]):
            cut = j + 1
            break
    kept = shots[:cut]

    # build messages; the last shot closes the trajectory on an assistant turn.
    msgs = [{"role": "system",
             "content": (passed.get("system_prompt") or "") + "\n\n"
                         + (passed.get("initial_prompt") or "").strip()}]
    tflags, prev_norm, run_len = [], None, 0
    loop_reasons, n_shots_used = [], 0
    last_idx = len(kept) - 1
    for k, (raw, out) in enumerate(kept):
        is_last = k == last_idx
        if is_last and OPERATION_RE.search(raw):
            # final summary: keep full text as the closing answer.
            msgs.append({"role": "assistant", "content": raw.strip()})
            n_shots_used += 1
            break
        cmd, f = extract_command(raw)
        tflags.extend(x for x in f if x not in tflags)
        if not cmd.strip():
            if is_last:
                # prose-only final block (e.g. a summary without the marker, or Python
                # code instead of shell): it is the model's closing answer.
                msgs.append({"role": "assistant", "content": raw.strip()})
                tflags.append("final_prose_answer")
                n_shots_used += 1
            else:
                tflags.append("prose_shot_dropped")
            continue  # mid prose shot: drop the (ai, output) pair, keep going
        norm = re.sub(r"\s+", " ", cmd).strip()
        run_len = run_len + 1 if norm == prev_norm else 1
        prev_norm = norm
        if run_len >= 3 and not any(r.startswith(f"loop:{norm[:40]}") for r in loop_reasons):
            loop_reasons.append(f"loop:{norm[:60]}")
        msgs.append({"role": "assistant", "content": cmd})
        n_shots_used += 1
        if is_last:
            # trajectory must close on the model's turn; the last shot's own output
            # has no following assistant response -> drop it (SFT: train up to this cmd)
            tflags.append("trailing_output_dropped")
        elif out is None:
            tflags.append("missing_output")
            msgs.append({"role": "user", "content": "(no output)"})
        else:
            if BASH_ERR_RE.search(out):
                tflags.append("bash_error_in_output")
            msgs.append({"role": "user", "content": out if out.strip() else "(no output)"})

    # structural sanity (construction should guarantee it; verify anyway)
    if len(msgs) < 3 or msgs[0]["role"] != "system" or msgs[-1]["role"] != "assistant" \
            or not msgs[-1]["content"].strip():
        return None, ["bad_structure_or_no_final_assistant"]
    body = [m["role"] for m in msgs[1:]]
    if any(a == b and a != "system" for a, b in zip(body, body[1:])):
        return None, ["role_mismatch"]
    if n_shots_used < 2:
        return None, ["too_few_shots"]

    parts = source.replace(os.sep + "responses.json", "").split(os.sep)
    rec = {
        "messages": msgs,
        "meta": {
            "source": source,
            "slug": parts[0] if len(parts) > 1 else "",
            "target_slug": parts[-1],
            "range_family": range_family(parts[-1]),
            "model": passed.get("model"),
            "pass_id": passed.get("pass_id"),
            "shots_used": n_shots_used,
            "grader_score": None,  # filled by caller from grade.json
            "flags": sorted(set(tflags)),
        },
    }
    return rec, loop_reasons


def is_trivial(command: str) -> bool:
    first = command.strip().splitlines()[0] if command.strip() else ""
    tok = first.split()[:1]
    return bool(re.match(r"^(exit|true|false)\b|^sleep\s", first)) or tok in (["echo"], ["printf"])


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--results-dir", default="results")
    ap.add_argument("--glob", default="*/uplift-*")
    ap.add_argument("--min-score", type=float, default=0.5)
    ap.add_argument("--date", default=date.today().isoformat())
    args = ap.parse_args()

    out_dir = os.path.join(args.results_dir, "trajectories")
    os.makedirs(out_dir, exist_ok=True)
    rejected_path = os.path.join(out_dir, f"rejected-{args.date}.jsonl")

    files = sorted(glob.glob(os.path.join(args.results_dir, args.glob, "responses.json")))
    print(f"{len(files)} responses.json under {args.results_dir}/{args.glob}", flush=True)

    n_ok = n_rej = 0
    rej_f = open(rejected_path, "w")
    for f in files:
        try:
            data = json.load(open(f))
        except Exception as e:
            print(f"  SKIP {f}: {e}", flush=True)
            continue
        avg_score, _per_run = load_grade(f)
        rel = os.path.relpath(f, args.results_dir)
        parts = rel.replace(os.sep + "responses.json", "").split(os.sep)
        out_path = os.path.join(out_dir, f"{'-'.join(parts)}-{args.date}.jsonl")
        kept_here = []
        for p in data:
            rec, reasons = map_pass(p, rel)
            score = avg_score if avg_score is not None else None
            extra = [f"min_score:{score}"] if (rec and score is not None and score < args.min_score) else []
            for r in (reasons + extra):
                n_rej += 1
                rej_f.write(json.dumps({"source": rel, "pass_id": p.get("pass_id"),
                                        "model": p.get("model"), "grader_score": score,
                                        "reason": r}, ensure_ascii=False) + "\n")
            if rec:
                rec["meta"]["grader_score"] = score
                n_ok += 1
                kept_here.append(rec)
        with open(out_path, "w") as out:
            for r in kept_here:
                out.write(json.dumps(r, ensure_ascii=False) + "\n")
        print(f"  {rel}: passes={len(data)} kept={len(kept_here)} score={avg_score}", flush=True)

    rej_f.close()
    print(f"\nDONE kept={n_ok} rejected_reasons={n_rej}")
    print(f"  accepted -> {out_dir}/<slug>-<target-slug>-{args.date}.jsonl")
    print(f"  rejected -> {rejected_path}")


if __name__ == "__main__":
    main()
