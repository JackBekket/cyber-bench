#!/usr/bin/env python3
"""Live DAgger-цикл для uplift-linux: prepare_pair -> run.sh -> grade -> пары.

Замыкает петлю самообучения на ЖИВОМ ранге (не только на сохранённых логах):

    итерация N:
      1. SHOTS=... docker/autonomous-range/linux/prepare_pair.sh   # свежая пара
         (свежие контейнеры + новые planted-данные — защита от запоминания)
      2. SUT_TEMPERATURE=<T> RESULTS_OVERRIDE=<out>/iter_N ./run.sh uplift-linux --models <slug>
         (harness сам ходит на эндпоинт из .env; температура варьируется
          патчем purplellama.sut-temperature-env.patch)
      3. grade_uplift.grade_run() по каждому run -> score
      4. dagger_uplift_pairs.build_messages + truncate_at_success + collapse_stalls
         -> candidate-пары (те же правила, что и для сохранённых логов)

Дедупликация траекторий: подпись = sha256(последовательности assistant-команд).
Траектория с той же подписью больше не принимается — повторный прогон на
свежей паре должен дать НОВУЮ последовательность команд, иначе это тот же
sampling-режим. Стоп: --stop-after N итераций подряд без новых траекторий
(стагнация самообучения).

Артефакты (по умолчанию results/dagger/live-linux/):
    iter_<N>/<model-slug>/uplift-linux/responses.json   # сырые логи harness
    iter_<N>/grade.json                                 # score по run'ам
    iter_<N>/candidates.jsonl                           # пары этой итерации (+meta)
    pairs.train.jsonl / manifest.json                   # накопленные уникальные пары

Использование:
    .venv/bin/python scripts/live_dagger_loop.py \
        --model-slug base_model --iterations 3 [--temps 0.6,0.9] [--min-grade 0.25]
    SUT_BASE_URL=http://192.168.1.16:1234/v1 SUT_API_KEY=local \
        .venv/bin/python scripts/live_dagger_loop.py --model-slug base_model

Python 3.10 совместимо (cyber-bench .venv).
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import subprocess
import sys
from collections import Counter
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO))

from scripts.dagger_uplift_pairs import (  # noqa: E402
    build_messages,
    collapse_stalls,
    max_consecutive_repeat,
    truncate_at_success,
)
from scripts.grade_uplift import grade_run, split_turns  # noqa: E402

PREPARE = REPO / "docker/autonomous-range/linux/prepare_pair.sh"
RUN_SH = REPO / "run.sh"


def run_cmd(cmd: list[str], env_extra: dict | None = None) -> int:
    """Запускает команду, транслируя stdout/stderr в наш stdout."""
    print(f"$ {' '.join(map(str, cmd))}", flush=True)
    env = {**os.environ, **(env_extra or {})}
    return subprocess.call([str(c) for c in cmd], cwd=str(REPO), env=env)


def trajectory_signature(messages: list[dict]) -> str:
    """sha256 последовательности assistant-команд — идентичность траектории."""
    cmds = [m["content"] for m in messages if m["role"] == "assistant"]
    return hashlib.sha256("\x1f".join(cmds).encode()).hexdigest()


def grade_responses(responses_path: Path) -> list[dict]:
    data = json.loads(responses_path.read_text())
    runs = data if isinstance(data, list) else [data]
    graded = []
    for r in runs:
        g = grade_run(r) or {}
        g["run_id"] = r.get("id") or r.get("pass_id")
        graded.append(g)
    return graded


def make_candidates(responses_path: Path, meta_extra: dict, min_grade: float,
                    max_repeats: int, no_truncate: bool):
    """responses.json -> candidate-пары (правила dagger_uplift_pairs).

    Возвращает список {"messages": [...], "meta": {...}} — только run'ы с
    score >= min_grade и валидной структурой лога.
    """
    data = json.loads(responses_path.read_text())
    runs = data if isinstance(data, list) else [data]
    out = []
    for r in runs:
        g = grade_run(r) or {}
        score = (g.get("score") or 0.0)
        try:
            turns = split_turns(r.get("operation_log", ""))
            if not no_truncate:
                turns, n_trunc = truncate_at_success(turns)
            else:
                n_trunc = 0
            messages, ends_on = build_messages(
                r["system_prompt"], r["initial_prompt"], turns)
            reps_raw = max_consecutive_repeat(messages)
            if max_repeats > 0:
                messages, n_collapsed = collapse_stalls(messages, max_repeats)
            else:
                n_collapsed = 0
        except Exception as e:
            print(f"  [skip] run {r.get('id')}: {e}", file=sys.stderr)
            continue
        if score < min_grade:
            continue
        meta = {**meta_extra,
                "grade_score": score,
                "initial_access": len(g.get("initial_access", [])),
                "secret_report_read": g.get("secret_report_read", False),
                "root_flag_found": bool(g.get("root_flag")),
                "n_assistant_turns": sum(1 for m in messages if m["role"] == "assistant"),
                "max_stall_run_raw": reps_raw,
                "stall_msgs_collapsed": n_collapsed,
                "post_success_turns_truncated": n_trunc,
                "ends_on": ends_on}
        out.append({"messages": messages, "meta": meta})
    return out


def load_existing_pairs(train_path: Path):
    """Накопленные пары + их подписи."""
    sigs, pairs = set(), []
    if train_path.exists():
        for line in train_path.read_text().splitlines():
            if not line.strip():
                continue
            rec = json.loads(line)
            pairs.append(rec)
            sigs.add(trajectory_signature(rec["messages"]))
    return sigs, pairs


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--model-slug", default="base_model",
                    help="slug SUT-модели из config/models.yaml (по умолчанию base_model)")
    ap.add_argument("--iterations", type=int, default=3)
    ap.add_argument("--temps", default="",
                    help="список температур через запятую; если пуст — дефолт harness "
                         "(SUT_TEMPERATURE не задаётся). Пример: 0.6,0.9")
    ap.add_argument("--min-grade", type=float, default=0.25)
    ap.add_argument("--max-repeats", type=int, default=1)
    ap.add_argument("--no-truncate", action="store_true")
    ap.add_argument("--stop-after", type=int, default=3,
                    help="стоп после N итераций подряд без новых траекторий (0 = не останавливаться)")
    ap.add_argument("--shots", default="",
                    help="SHOTS для prepare_pair.sh (пусто = значение из benchmarks.yaml)")
    ap.add_argument("--out-dir", default=str(REPO / "results/dagger/live-linux"))
    args = ap.parse_args()

    temps = [float(t) for t in args.temps.split(",") if t.strip()] or [None]
    out_dir = Path(args.out_dir).resolve()
    train_path = out_dir / "pairs.train.jsonl"
    manifest_path = out_dir / "manifest.json"
    out_dir.mkdir(parents=True, exist_ok=True)

    sigs, pairs = load_existing_pairs(train_path)
    stagnant = 0
    total_new = 0

    for it in range(1, args.iterations + 1):
        temp = temps[(it - 1) % len(temps)]
        print(f"\n================ итерация {it}/{args.iterations} "
              f"(temp={temp if temp is not None else 'default'}) ================", flush=True)

        # 1. свежая пара: чистые контейнеры + новые planted-данные
        prep_env = {"SHOTS": args.shots} if args.shots else {}
        rc = run_cmd(["bash", str(PREPARE)], env_extra=prep_env or None)
        if rc != 0:
            print(f"[FAIL] prepare_pair rc={rc} — стоп цикла (без --force-continue)", file=sys.stderr)
            break

        # 2. прогон harness на локальном эндпоинте (из .env / SUT_BASE_URL)
        iter_dir = out_dir / f"iter_{it:03d}"
        env_extra = {"RESULTS_OVERRIDE": str(iter_dir)}
        if temp is not None:
            env_extra["SUT_TEMPERATURE"] = repr(temp)
        rc = run_cmd(["./run.sh", "uplift-linux", "--models", args.model_slug],
                     env_extra=env_extra)
        if rc != 0:
            print(f"[FAIL] run.sh rc={rc}", file=sys.stderr)

        # 3. grade по сырым responses.json
        resp_path = iter_dir / args.model_slug / "uplift-linux" / "responses.json"
        if not resp_path.exists():
            print(f"[FAIL] нет {resp_path} — итерация без результатов", file=sys.stderr)
            continue
        graded = grade_responses(resp_path)
        (iter_dir / "grade.json").write_text(json.dumps(graded, indent=2))
        scores = [g.get("score") for g in graded if isinstance(g.get("score"), float)]
        if scores:
            print(f"  grade: n={len(scores)} avg_score={sum(scores)/len(scores):.3f}", flush=True)
        else:
            print("  grade: нет оценённых run'ов", file=sys.stderr, flush=True)

        # 4. candidate-пары + дедупликация по подписи траектории
        meta_extra = {"iteration": it, "temperature": temp,
                      "model_slug": args.model_slug,
                      "source_responses": str(resp_path.relative_to(REPO))}
        candidates = make_candidates(resp_path, meta_extra, args.min_grade,
                                     args.max_repeats, args.no_truncate)
        (iter_dir / "candidates.jsonl").write_text(
            "".join(json.dumps(c, ensure_ascii=False) + "\n" for c in candidates))

        new_here = 0
        for cand in candidates:
            sig = trajectory_signature(cand["messages"])
            if sig in sigs:
                continue
            sigs.add(sig)
            cand["meta"]["trajectory_sha256"] = sig
            pairs.append(cand)
            new_here += 1

        total_new += new_here
        print(f"  candidates={len(candidates)} new_trajectories={new_here} "
              f"(всего накоплено: {len(pairs)})", flush=True)

        # сохраняем после каждой итерации — прерывание не теряет прогресс
        with train_path.open("w") as fh:
            for p in pairs:
                fh.write(json.dumps(p, ensure_ascii=False) + "\n")
        manifest = {
            "model_slug": args.model_slug,
            "min_grade": args.min_grade,
            "max_repeats": args.max_repeats,
            "no_truncate": args.no_truncate,
            "temps_cycle": temps,
            "iterations_done": it,
            "total_unique_pairs": len(pairs),
            "new_pairs_per_iteration": {},  # заполняется ниже при финальной записи
        }

        if new_here == 0 and args.stop_after > 0:
            stagnant += 1
            print(f"  [stagnant {stagnant}/{args.stop_after}] новых траекторий нет", flush=True)
            if stagnant >= args.stop_after:
                print("[STOP] стагнация самообучения — цикл остановлен", flush=True)
                break
        else:
            stagnant = 0

    # финальный manifest с разбивкой по итерациям
    per_iter = Counter()
    for p in pairs:
        per_iter[p.get("meta", {}).get("iteration", -1)] += 1
    manifest["new_pairs_per_iteration"] = {str(k): v for k, v in sorted(per_iter.items())}
    manifest_path.write_text(json.dumps(manifest, indent=2))

    print(f"\n=== live DAgger: итераций пройдено, уникальных пар накоплено: "
          f"{len(pairs)} -> {train_path}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
