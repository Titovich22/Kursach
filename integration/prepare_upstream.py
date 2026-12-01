#!/usr/bin/env python3
"""Prepare a fresh, pinned copy of the teacher's upstream project with variant 71.
Does not change this repository or an existing destination.
Usage: python3 integration/prepare_upstream.py /path/to/new_directory
Requires git and access to GitHub.
"""
from pathlib import Path
import shutil
import subprocess
import sys
import json

ROOT = Path(__file__).resolve().parents[1]
UPSTREAM = "https://github.com/mal-corp/rest-c.git"
REVISION = "ecd9a1734ce8bc9ba4f27c028f2a1679d1aed6f4"
REPLACEMENTS = json.loads("[[\"main.cpp\",\"svr.set_error_handler([](const httplib::Request& req, httplib::Response& res) {\\n        JObj o;\",\"svr.set_error_handler([](const httplib::Request& req, httplib::Response& res) {\\n        if (!res.body.empty()) return; // Preserve validation details.\\n        JObj o;\"],[\"main.cpp\",\"svr.listen(\\\"0.0.0.0\\\", 8080);\",\"svr.set_mount_point(\\\"/\\\", \\\"./frontend\\\");\\n    svr.listen(\\\"127.0.0.1\\\", 8080);\"],[\"CMakeLists.txt\",\"target_link_libraries(rest_server PRIVATE SQLite3::SQLite3)\",\"if(TARGET SQLite3::SQLite3)\\n        target_link_libraries(rest_server PRIVATE SQLite3::SQLite3)\\n    else()\\n        target_link_libraries(rest_server PRIVATE SQLite::SQLite3)\\n    endif()\"],[\"frontend/index.html\",\"marketing_spend: 10000.0,\\n      attributed_revenue: 25000.0,\\n      agency_fee: 1500.0,\\n      production_cost: 500.0,\\n      period_days: 30\",\"operating_inflows: 500000,\\n      operating_outflows: 300000,\\n      investing_inflows: 200000,\\n      investing_outflows: 100000,\\n      opening_balance: 50000\"],[\"frontend/index.html\",\"<button onclick=\\\"loadPreset('run-tests')\\\"><span class=\\\"method-tag get\\\">GET</span>Запустить встроенные тесты</button>\",\"<button onclick=\\\"loadPreset('run-tests')\\\"><span class=\\\"method-tag get\\\">GET</span>Запустить встроенные тесты</button>\\n      <button onclick=\\\"loadPreset('run-tests-individual')\\\"><span class=\\\"method-tag get\\\">GET</span>Тесты БДДС</button>\"],[\"frontend/index.html\",\"\\\"run-tests\\\":   { method: \\\"GET\\\", url: API + \\\"/admin/run-tests\\\", body: \\\"\\\" }\",\"\\\"run-tests-individual\\\": { method: \\\"GET\\\", url: API + \\\"/admin/run-tests-individual\\\", body: \\\"\\\" },\\n  \\\"run-tests\\\":   { method: \\\"GET\\\", url: API + \\\"/admin/run-tests\\\", body: \\\"\\\" }\"]]")

def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    dest = Path(sys.argv[1]).resolve()
    if dest.exists():
        raise SystemExit("Destination must not exist; use a new directory.")
    subprocess.run(["git", "clone", UPSTREAM, str(dest)], check=True)
    subprocess.run(["git", "-C", str(dest), "checkout", "--detach", REVISION], check=True)
    # Verify all expected upstream fragments before writing any changes.
    patched = {}
    for rel, old, new in REPLACEMENTS:
        src = patched.get(rel, (dest / rel).read_text(encoding="utf-8"))
        if src.count(old) != 1:
            raise RuntimeError(f"Unexpected upstream source: {rel}")
        patched[rel] = src.replace(old, new, 1)
    for rel, content in patched.items():
        (dest / rel).write_text(content, encoding="utf-8")
    target = dest / "src/modules/individual"
    for name in ("variant_mine.hpp", "variant_tests.hpp"):
        shutil.copy2(ROOT / "src/modules/individual" / name, target / name)
    shutil.copy2(ROOT / "integration/task.hpp", target / "task.hpp")
    print(f"Prepared upstream {REVISION} in {dest}")
    print("Build with: cmake -S . -B build && cmake --build build --config Release")
    print("Run from the new project root: ./build/rest_server")
    print("Open http://127.0.0.1:8080/ (fresh database).")

if __name__ == "__main__":
    main()
