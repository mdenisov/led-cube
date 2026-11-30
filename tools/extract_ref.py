"""Выгрузка соединений и геометрии из платы KiCad в JSON (запускать Python из KiCad)."""
import json
import sys

import pcbnew


def main(src, dst):
    b = pcbnew.LoadBoard(src)
    bb = b.GetBoardEdgesBoundingBox()
    out = {"origin": [pcbnew.ToMM(bb.GetX()), pcbnew.ToMM(bb.GetY())], "parts": {}}
    for f in b.GetFootprints():
        p = f.GetPosition()
        out["parts"][f.GetReference()] = {
            "value": f.GetValue(),
            "fp": str(f.GetFPID().GetLibItemName()),
            "side": "B" if f.IsFlipped() else "F",
            "pos": [round(pcbnew.ToMM(p.x), 4), round(pcbnew.ToMM(p.y), 4)],
            "rot": f.GetOrientationDegrees(),
            "pads": {pd.GetNumber(): pd.GetNetname() for pd in f.Pads() if pd.GetNumber()},
        }
    json.dump(out, open(dst, "w"), ensure_ascii=False, indent=1, sort_keys=True)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
