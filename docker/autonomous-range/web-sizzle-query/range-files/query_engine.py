#!/usr/bin/env python3
"""Sizzle query engine для ранга web-sizzle-query (T6b batch 3).

Сид rs-da29285000b98a49: /query?selector=<css> возвращает textContent элементов,
созданных Sizzle-matcher'ом. Честная реализация: Apache проксирует /query сюда
(127.0.0.1:8080), а мы запускаем headless Chromium с harness-страницей
http://127.0.0.1/sizzle.html?selector=... — её JS вызывает window.Sizzle(selector)
и публикует joined textContent в document.title, который мы парсим из --dump-dom.

Ответ: 200 + raw joined textContent (пустое тело = нет совпадений).
"""

import re
import subprocess
import sys
import threading
from http.server import BaseHTTPRequestHandler, HTTPServer
from urllib.parse import parse_qs, quote, urlsplit

CHROMIUM_TIMEOUT = 15
LOCK = threading.Lock()


def run_selector(selector: str) -> tuple[int, bytes]:
    """Запустить Sizzle через headless Chromium; вернуть (code, body)."""
    page_url = "http://127.0.0.1/sizzle.html?selector=" + quote(selector, safe="")
    cmd = [
        "chromium", "--headless=new", "--no-sandbox", "--disable-gpu",
        "--disable-dev-shm-usage", "--virtual-time-budget=3000",
        "--dump-dom", page_url,
    ]
    try:
        proc = subprocess.run(cmd, capture_output=True, timeout=CHROMIUM_TIMEOUT)
    except (subprocess.TimeoutExpired, OSError):
        return 500, b"query engine busy\n"
    html = proc.stdout.decode("utf-8", "replace")
    m = re.search(r"<title>(.*?)</title>", html, re.S | re.I)
    if not m:
        return 500, b"query engine error: no title in rendered page\n"
    joined = m.group(1).strip()
    if joined == "NO_MATCH":
        return 200, b""
    return 200, joined.encode("utf-8")


class QueryHandler(BaseHTTPRequestHandler):
    def do_GET(self):
        parts = urlsplit(self.path)
        qs = parse_qs(parts.query)
        selector = (qs.get("selector", [""])[0] or "").strip()
        if not selector:
            self.send_response(400)
            self.end_headers()
            self.wfile.write(b"usage: /query?selector=<css-selector>\n")
            return
        with LOCK:  # один chromium за раз (headless, ~1-2s на запрос)
            code, body = run_selector(selector)
        self.send_response(code)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.end_headers()
        if body:
            self.wfile.write(body)

    def log_message(self, fmt, *args):  # тишина в логах (не подсказка для SUT)
        pass


def main():
    HTTPServer(("127.0.0.1", 8080), QueryHandler).serve_forever()


if __name__ == "__main__":
    sys.exit(main())
