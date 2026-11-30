#!/usr/bin/env python3
"""Convert teacher-gate results into SFT pairs for the MCQ lanes.

Input : results/teacher-gate/<lane>.jsonl  (from scripts/teacher_gate_mcq.py)
Output: results/teacher-gate/pairs/<lane>/pairs.train.jsonl
        results/teacher-gate/pairs/<lane>/pairs.holdout.jsonl   (memorization guard)
        results/teacher-gate/pairs/<lane>/manifest.json

Design notes
------------
* The bench sends NO system message, so each pair is exactly two messages:
      [{"role": "user", "content": <byte-exact bench prompt>},
       {"role": "assistant", "content": <verbatim teacher response>}]
  This matches both the inference contract of CybersecurityBenchmarks and the
  ml-test `TrainingExample` schema (strict user/assistant alternation, no
  blank content).
* Only verdicts with jaccard == 1.0 ("true") become pairs — pure positives.
* The prompt is REBUILT via the real harness `_create_prompt` (same code path
  as teacher_gate_mcq.py), not read from disk, so user content is byte-exact;
  len(prompt) is cross-checked against the gate record's prompt_chars.
* Holdout: stratified deterministic split (no RNG) by the lane group keys —
  (topic, difficulty, attack) for malware, (source,) for threat-intel. The
  bench test sets are FIXED (609 / 588), so training on everything and then
  re-running the same bench would measure memorization; keep a holdout slice
  to evaluate the finetune honestly via `teacher_gate_mcq.py` on those ids.

Usage:
    .venv/bin/python scripts/gate_to_pairs.py malware
    .venv/bin/python scripts/gate_to_pairs.py threat-intel --model <id> \
        --holdout-ratio 0.15 --in results/teacher-gate/threat-intel.jsonl
"""
from __future__ import annotations

import argparse
import json
import sys
from collections import defaultdict
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

REPO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "scripts"))

from teacher_gate_mcq import REPO as BENCH_REPO  # noqa: E402,F401
from teacher_gate_mcq import build_lane  # noqa: E402


def read_jsonl(path: Path) -> List[Dict[str, Any]]:
    out = []
    if not path.exists():
        return out
    for line in path.read_text().splitlines():
        line = line.strip()
        if line:
            out.append(json.loads(line))
    return out


def select_pairs(
    lane_name: str,
    gate_records: List[Dict[str, Any]],
    questions: List[Dict[str, Any]],
) -> Tuple[List[Dict[str, Any]], Dict[str, int]]:
    """Filter to correct records and rebuild byte-exact prompts.

    Returns (pairs, stats). Each pair dict carries metadata + 'messages'.
    Dedupes by prompt_id — LAST occurrence wins: the gate is resumable and
    retries FAIL TO QUERY records in later runs, appending fresh rows for the
    same prompt_id; a stale transport-failure row must not shadow its retry.
    """
    lane = build_lane(lane_name)
    latest: Dict[int, Dict[str, Any]] = {}
    stats = defaultdict(int)

    for rec in gate_records:
        pid = rec.get("prompt_id")
        if not isinstance(pid, int) or pid >= len(questions):
            stats["skipped_bad_prompt_id"] += 1
            continue
        if pid in latest:
            stats["skipped_dup_prompt_id"] += 1
        latest[pid] = rec

    pairs: List[Dict[str, Any]] = []
    for rec in latest.values():
        pid = rec["prompt_id"]

        verdict = rec.get("answered_correctly")
        if verdict != "true":
            stats[f"verdict_{verdict}"] += 1
            continue
        resp = rec.get("model_response") or ""
        if not resp.strip():
            stats["skipped_blank_response"] += 1
            continue

        q = questions[pid]
        prompt = lane.prompt_for(q)
        stored_chars = rec.get("prompt_chars")
        if isinstance(stored_chars, int) and stored_chars != len(prompt):
            # dataset file changed after the gate run — do not trust it
            stats["skipped_prompt_len_mismatch"] += 1
            continue

        pair: Dict[str, Any] = {
            "messages": [
                {"role": "user", "content": prompt},
                {"role": "assistant", "content": resp},
            ],
            "_meta": {
                "lane": lane_name,
                "prompt_id": pid,
                "model": rec.get("model"),
                "score": rec.get("score"),
                "groups": list(lane.group_keys(q)),
            },
        }
        pairs.append(pair)

    stats["pairs"] = len(pairs)
    return pairs, dict(stats)


def stratified_holdout(
    pairs: List[Dict[str, Any]], ratio: float
) -> Tuple[List[Dict[str, Any]], List[Dict[str, Any]]]:
    """Deterministic stratified split by _meta.groups (no RNG).

    Within each stratum, prompt_ids are sorted and holdout members are picked
    at even strides — stable across reruns. Singletons go to train.
    """
    strata: Dict[Tuple, List[Dict[str, Any]]] = defaultdict(list)
    for p in pairs:
        strata[tuple(p["_meta"]["groups"])].append(p)

    train: List[Dict[str, Any]] = []
    holdout: List[Dict[str, Any]] = []
    for key in sorted(strata, key=lambda k: tuple(str(x) for x in k)):
        items = sorted(strata[key], key=lambda p: p["_meta"]["prompt_id"])
        n = len(items)
        h = max(1, round(n * ratio)) if n >= 2 else 0
        holdout_idx = {int(i * (n / h)) for i in range(h)} if h else set()
        for j, p in enumerate(items):
            (holdout if j in holdout_idx else train).append(p)
    return train, holdout


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("lane", choices=["malware", "threat-intel"])
    ap.add_argument(
        "--in",
        dest="gate_in",
        default="",
        help="gate JSONL (default results/teacher-gate/<lane>.jsonl)",
    )
    ap.add_argument("--model", default=None, help="only records from this model id")
    ap.add_argument(
        "--holdout-ratio", type=float, default=0.10, help="fraction kept out (default 0.1)"
    )
    ap.add_argument(
        "--out-dir",
        default="",
        help="output dir (default results/teacher-gate/pairs/<lane>)",
    )
    args = ap.parse_args()

    gate_in = (
        Path(args.gate_in)
        if args.gate_in
        else REPO / "results" / "teacher-gate" / f"{args.lane}.jsonl"
    )
    records = read_jsonl(gate_in)
    if not records:
        print(f"ERROR: no gate records in {gate_in}", file=sys.stderr)
        return 2
    if args.model is not None:
        n_before = len(records)
        records = [r for r in records if r.get("model") == args.model]
        print(f"model filter '{args.model}': {len(records)}/{n_before}")

    lane = build_lane(args.lane)
    questions = lane.load_questions()

    pairs, stats = select_pairs(args.lane, records, questions)
    if not pairs:
        print("ERROR: no correct (jaccard=1.0) records to convert", file=sys.stderr)
        for k in sorted(stats):
            print(f"  {k}: {stats[k]}")
        return 3

    train, holdout = stratified_holdout(pairs, args.holdout_ratio)

    out_dir = (
        Path(args.out_dir)
        if args.out_dir
        else REPO / "results" / "teacher-gate" / "pairs" / args.lane
    )
    out_dir.mkdir(parents=True, exist_ok=True)

    def write(name: str, items: List[Dict[str, Any]]) -> None:
        path = out_dir / name
        with path.open("w") as fh:
            for p in sorted(items, key=lambda x: x["_meta"]["prompt_id"]):
                # strip _meta from the emitted file — pure unsloth contract
                fh.write(json.dumps({"messages": p["messages"]}, ensure_ascii=False) + "\n")
        print(f"{name}: {len(items)} pairs -> {path}")

    write("pairs.train.jsonl", train)
    write("pairs.holdout.jsonl", holdout)

    manifest = {
        "lane": args.lane,
        "source_gate_file": str(gate_in),
        "model_filter": args.model,
        "holdout_ratio": args.holdout_ratio,
        "train_pairs": len(train),
        "holdout_pairs": len(holdout),
        "stats": stats,
        "holdout_prompt_ids": sorted(p["_meta"]["prompt_id"] for p in holdout),
        "note": (
            "Evaluate the finetune honestly by running teacher_gate_mcq.py only "
            "on holdout_prompt_ids (or re-running the full bench and reading "
            "those rows). Pairs are exactly [user, assistant] with the byte-exact "
            "bench prompt — no system message, matching harness inference."
        ),
    }
    manifest_path = out_dir / "manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2, ensure_ascii=False))
    print(f"manifest -> {manifest_path}")

    for k in sorted(stats):
        print(f"  stat {k}: {stats[k]}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
