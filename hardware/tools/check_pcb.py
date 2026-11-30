"""DRC платы с группировкой нарушений.

Запуск: python3 check_pcb.py main|sec [--refill] [--types t1,t2] [--all]
По умолчанию печатает только ошибки и сводку; код возврата 0 — ошибок нет.
"""
import argparse
import collections
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CLI = "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("board")
    ap.add_argument("--refill", action="store_true")
    ap.add_argument("--types", default="")
    ap.add_argument("--all", action="store_true", help="печатать и предупреждения")
    a = ap.parse_args()
    pcb = ROOT / f"cube_{a.board}" / f"cube_{a.board}.kicad_pcb"
    with tempfile.TemporaryDirectory() as tmp:
        rep = Path(tmp) / "drc.json"
        args = [CLI, "pcb", "drc", "--schematic-parity", "--severity-all", "--format", "json", "-o", str(rep)]
        if a.refill:
            args += ["--refill-zones", "--save-board"]
        subprocess.run(args + [str(pcb)], capture_output=True, text=True)
        d = json.load(open(rep))
    want = set(filter(None, a.types.split(",")))
    sections = {"нарушения": d["violations"], "не разведено": d["unconnected_items"],
                "схема↔плата": d["schematic_parity"]}
    errors = 0
    for title, vs in sections.items():
        cnt = collections.Counter((v["severity"], v["type"]) for v in vs)
        errors += sum(c for (sev, _t), c in cnt.items() if sev == "error")
        print(f"{title}: {len(vs)}", dict(cnt) if cnt else "")
        for v in vs:
            if want and v["type"] not in want:
                continue
            if not want and v["severity"] != "error" and not a.all:
                continue
            items = "; ".join(f"{i['description']} @({i['pos']['x']:.2f},{i['pos']['y']:.2f})" for i in v["items"])
            print(f"   {v['severity'][0]} {v['type']}: {v['description']} | {items}")
    print(f"ИТОГО ошибок: {errors}")
    sys.exit(0 if errors == 0 else 1)


if __name__ == "__main__":
    main()
