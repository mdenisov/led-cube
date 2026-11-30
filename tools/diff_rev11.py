"""Сравнение соединений rev 1.2 (design.py) с эталоном rev 1.1 (ref/rev11_*.json).

Сравнение по деталям: для каждого обозначения — к каким цепям подключены выводы.
Имена цепей rev 1.1 переводятся через NET_RENAME. У двухвыводных неполярных деталей
(R, C, перемычки) порядок выводов не важен — нумерация в библиотеках EasyEDA и KiCad разная.
"""
import json
import sys
from pathlib import Path

import design

ROOT = Path(__file__).resolve().parent.parent
UNORDERED = ("R", "C", "JP")


def unordered(ref):
    return ref.rstrip("0123456789") in UNORDERED


def norm(ref, pins):
    pins = {k: v for k, v in pins.items() if v}
    if unordered(ref):
        return tuple(sorted(pins.values()))
    return tuple(sorted(pins.items(), key=lambda kv: int(kv[0]) if kv[0].isdigit() else kv[0]))


def main(board):
    rename = design.REF_RENAME_MAIN if board == "main" else design.REF_RENAME_SEC
    ref = json.load(open(ROOT / "ref" / f"rev11_{board}.json"))["parts"]
    old = {}
    for r, p in ref.items():
        pins = {k: design.NET_RENAME.get(v, v) for k, v in p["pads"].items()}
        old[rename.get(r, r)] = norm(r, pins)
    new = {p["ref"]: norm(p["ref"], p["pins"]) for p in design.BOARDS[board]["parts"]}

    same = sorted(r for r in new if old.get(r) == new[r])
    print(f"без изменений ({len(same)}): {' '.join(same)}\n")
    for r in sorted(new):
        if r not in old:
            print(f"+ {r}: {new[r]}")
    for r in sorted(old):
        if r not in new:
            print(f"- {r}: {old[r]}")
    for r in sorted(new):
        if r in old and old[r] != new[r]:
            print(f"~ {r}:\n    было  {old[r]}\n    стало {new[r]}")


if __name__ == "__main__":
    main(sys.argv[1])
