"""Проверка схемы: netlist из kicad-cli против design.py и отчёт ERC.

Запуск: python3 check_sch.py main|sec  (код возврата 0 — всё сходится, ERC без ошибок)
"""
import json
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

import design

ROOT = Path(__file__).resolve().parent.parent
CLI = "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli"


def cli(*args):
    r = subprocess.run([CLI, *args], capture_output=True, text=True)
    if r.returncode not in (0, 5):  # 5 — найдены нарушения ERC
        raise RuntimeError(r.stdout + r.stderr)


def expected(board):
    nets = {}
    for p in design.BOARDS[board]["parts"]:
        for pin, net in p["pins"].items():
            if net:
                nets.setdefault(net, set()).add(f"{p['ref']}.{pin}")
    return nets


def actual(sch, tmp):
    out = Path(tmp) / "net.xml"
    cli("sch", "export", "netlist", "--format", "kicadxml", "-o", str(out), str(sch))
    root = ET.parse(out).getroot()
    nets = {}
    for n in root.iter("net"):
        name = n.get("name").lstrip("/")
        pins = {f"{x.get('ref')}.{x.get('pin')}" for x in n.iter("node")}
        if name.startswith("unconnected-"):
            continue
        nets[name] = pins
    comps = {c.get("ref"): c for c in root.iter("comp")}
    return nets, comps


def main(board):
    sch = ROOT / f"cube_{board}" / f"cube_{board}.kicad_sch"
    ok = True
    with tempfile.TemporaryDirectory() as tmp:
        nets, comps = actual(sch, tmp)
        exp = expected(board)
        for name in sorted(set(exp) | set(nets)):
            if exp.get(name) != nets.get(name):
                ok = False
                print(f"РАСХОЖДЕНИЕ {name}: ожидалось {sorted(exp.get(name, []))}, в схеме {sorted(nets.get(name, []))}")
        refs = {p["ref"] for p in design.BOARDS[board]["parts"]}
        if refs != set(comps):
            ok = False
            print("состав деталей отличается:", sorted(refs ^ set(comps)))
        print(f"netlist: {len(nets)} цепей, {len(comps)} деталей —", "совпадает" if ok else "ЕСТЬ РАСХОЖДЕНИЯ")

        erc = Path(tmp) / "erc.json"
        cli("sch", "erc", "--format", "json", "--severity-all", "-o", str(erc), str(sch))
        vs = [v for s in json.load(open(erc))["sheets"] for v in s["violations"]]
        for v in vs:
            items = "; ".join(i["description"] for i in v["items"])
            print(f"ERC {v['severity']}: {v['type']} — {v['description']} | {items}")
        errors = sum(v["severity"] == "error" for v in vs)
        print(f"ERC: {errors} ошибок, {len(vs) - errors} предупреждений")
        ok = ok and errors == 0
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main(sys.argv[1])
