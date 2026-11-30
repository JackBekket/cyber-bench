#!/usr/bin/env python3
"""Генератор патча purplellama.sut-temperature-env.patch.

Проблема: harness хардкодит DEFAULT_TEMPERATURE = 0.6 в
CybersecurityBenchmarks/benchmark/llms/llm_base.py, и все пять методов
openai.py берут её как значение параметра по умолчанию на момент импорта.
Для DAgger-цикла (scripts/live_dagger_loop.py) нужно варьировать temperature
между итерациями — иначе каждая итерация образует почти ту же траекторию
(свежие контейнеры, но один и тот же промпт + одна температура => тот же
sampling-режим).

Решение: читать константу из env SUT_TEMPERATURE при загрузке модуля.
Процесс harness запускается заново на каждом run.sh, поэтому per-run
переопределение работает без изменения сигнатур методов.

Пересборка после `git checkout -- CybersecurityBenchmarks/benchmark/llms/llm_base.py`:
    .venv/bin/python patches/make_sut_temperature_env_patch.py
"""
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
TARGET = REPO / "PurpleLlama" / "CybersecurityBenchmarks" / "benchmark" / "llms" / "llm_base.py"

OLD_IMPORTS = """import logging
import textwrap"""
NEW_IMPORTS = """import logging
import os
import textwrap"""

OLD = """DEFAULT_MAX_TOKENS = 2048
DEFAULT_TEMPERATURE = 0.6
DEFAULT_TOP_P = 0.9"""

NEW = '''# cyber-bench patch: SUT_TEMPERATURE из env (по умолчанию 0.6 — как upstream).
# Используется live-DAgger циклом для вариации sampling между итерациями;
# процесс harness стартует заново на каждом run, так что per-run override работает.
DEFAULT_MAX_TOKENS = 2048
DEFAULT_TEMPERATURE = float(os.environ.get("SUT_TEMPERATURE", "0.6"))
DEFAULT_TOP_P = 0.9'''


def main() -> None:
    src = TARGET.read_text(encoding="utf-8")

    if NEW in src:
        print(f"[OK] {TARGET.relative_to(REPO)}: уже патчен (SUT_TEMPERATURE)")
        return

    for old, new, label in (
        (OLD_IMPORTS, NEW_IMPORTS, "import os"),
        (OLD, NEW, "DEFAULT_TEMPERATURE env-hook"),
    ):
        count = src.count(old)
        assert count == 1, (
            f"Ожидалось ровно 1 вхождение блока для '{label}', нашлось {count}. "
            f"Возможно, upstream изменил llm_base.py — проверьте блок вручную."
        )
        src = src.replace(old, new)

    TARGET.write_text(src, encoding="utf-8")
    print(f"[OK] {TARGET.relative_to(REPO)}: DEFAULT_TEMPERATURE теперь читает SUT_TEMPERATURE")


if __name__ == "__main__":
    main()
