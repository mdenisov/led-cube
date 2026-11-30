"""Расстановка позиционных обозначений на шелкографии без наложений.

Для каждой детали перебирает места вокруг корпуса и берёт первое, где текст не задевает
площадки, чужую шелкографию, уже поставленные обозначения и край платы. Если места нет —
обозначение скрывается (оно остаётся на F.Fab/B.Fab для сборочного чертежа).

Запуск питоном KiCad: silk.py main|sec
"""
import sys
from pathlib import Path

import pcbnew

sys.path.insert(0, str(Path(__file__).resolve().parent))
import placement  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent

TEXT_H, TEXT_W, TEXT_T = 0.8, 0.7, 0.15  # минимум JLCPCB: высота 0.8 мм, линия 0.15 мм
PAD_GAP = 0.15  # зазор текста до площадок и маски
SILK_GAP = 0.1  # зазор до чужой шелкографии
EDGE_GAP = 0.3  # зазор до контура платы


def mm(v):
    return pcbnew.ToMM(v)


def rect(bb, grow=0.0):
    return (mm(bb.GetLeft()) - grow, mm(bb.GetTop()) - grow, mm(bb.GetRight()) + grow, mm(bb.GetBottom()) + grow)


def hit(a, b):
    return a[0] < b[2] and b[0] < a[2] and a[1] < b[3] and b[1] < a[3]


def obstacles(board, side):
    """Прямоугольники, которых должен избегать текст на стороне side ('F'/'B')."""
    silk = pcbnew.F_SilkS if side == "F" else pcbnew.B_SilkS
    mask = pcbnew.F_Mask if side == "F" else pcbnew.B_Mask
    cu = pcbnew.F_Cu if side == "F" else pcbnew.B_Cu
    pads, graphics = [], []
    for fp in board.GetFootprints():
        ref = fp.GetReference()
        for pad in fp.Pads():
            if pad.IsOnLayer(cu) or pad.IsOnLayer(mask):
                pads.append((ref, rect(pad.GetBoundingBox(), PAD_GAP)))
        for g in fp.GraphicalItems():
            if g.GetLayer() in (silk, mask) and g.GetClass() == "PCB_SHAPE":
                graphics.append((ref, rect(g.GetBoundingBox(), SILK_GAP)))
    return pads, graphics


def text_rect(cx, cy, length, vertical):
    w, h = length * TEXT_W + TEXT_T, TEXT_H + TEXT_T
    if vertical:
        w, h = h, w
    return (cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2)


def candidates(fp, length):
    """Места вокруг корпуса: сверху, снизу, слева, справа, затем углы и дальние позиции."""
    cy_bb = rect(fp.GetCourtyard(pcbnew.F_CrtYd if not fp.IsFlipped() else pcbnew.B_CrtYd).BBox())
    x0, y0, x1, y1 = cy_bb
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    hw = (length * TEXT_W + TEXT_T) / 2
    hh = (TEXT_H + TEXT_T) / 2
    out = []
    for d in (0.0, 0.4, 0.8, 1.2):
        out += [
            (cx, y0 - hh - d, False), (cx, y1 + hh + d, False),
            (x0 - hw - d, cy, False), (x1 + hw + d, cy, False),
            (x0 - hh - d, cy, True), (x1 + hh + d, cy, True),
            (x0 + hw, y0 - hh - d, False), (x1 - hw, y0 - hh - d, False),
            (x0 + hw, y1 + hh + d, False), (x1 - hw, y1 + hh + d, False),
        ]
    # запасной вариант: сетка вокруг детали, ближние точки первыми
    grid = []
    for i in range(-12, 13):
        for j in range(-12, 13):
            px, py = cx + i * 0.2, cy + j * 0.2
            for vert in (False, True):
                grid.append(((px - cx) ** 2 + (py - cy) ** 2, px, py, vert))
    out += [(px, py, vert) for _, px, py, vert in sorted(grid)]
    return out


def place(board):
    x0, y0 = placement.ORIGIN
    edge = (x0 + EDGE_GAP, y0 + EDGE_GAP, x0 + placement.SIZE - EDGE_GAP, y0 + placement.SIZE - EDGE_GAP)
    obs = {s: obstacles(board, s) for s in "FB"}
    placed = {"F": [], "B": []}
    hidden = []
    # сначала крупные детали — у них меньше вариантов
    fps = sorted(board.GetFootprints(), key=lambda f: -len(f.Pads()))
    for fp in fps:
        ref = fp.GetReference()
        val = fp.Value()
        val.SetLayer(pcbnew.B_Fab if fp.IsFlipped() else pcbnew.F_Fab)
        r = fp.Reference()
        if not r.IsVisible() and r.GetLayer() not in (pcbnew.F_SilkS, pcbnew.B_SilkS):
            continue
        if str(fp.GetFPID().GetLibItemName()) == "EdgePin_1x01":
            # краевые полуотверстия подписывать негде, их назначение видно на сборочном чертеже
            r.SetVisible(False)
            continue
        side = "B" if fp.IsFlipped() else "F"
        pads, graphics = obs[side]
        spot = None
        for cx, cy, vert in candidates(fp, len(ref)):
            tr = text_rect(cx, cy, len(ref), vert)
            if not (edge[0] <= tr[0] and tr[2] <= edge[2] and edge[1] <= tr[1] and tr[3] <= edge[3]):
                continue
            if any(hit(tr, p) for _, p in pads):
                continue
            if any(hit(tr, g) for _, g in graphics):
                continue
            if any(hit(tr, t) for t in placed[side]):
                continue
            spot = (cx, cy, vert, tr)
            break
        r.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(TEXT_W), pcbnew.FromMM(TEXT_H)))
        r.SetTextThickness(pcbnew.FromMM(TEXT_T))
        r.SetKeepUpright(True)
        if spot is None:
            r.SetVisible(False)
            hidden.append(ref)
            continue
        cx, cy, vert, tr = spot
        r.SetVisible(True)
        r.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_CENTER)
        r.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_CENTER)
        r.SetTextAngleDegrees(90 if vert else 0)
        r.SetTextPos(pcbnew.VECTOR2I(pcbnew.FromMM(cx), pcbnew.FromMM(cy)))
        placed[side].append(tr)
    return hidden


def main(board_name):
    path = ROOT / f"cube_{board_name}" / f"cube_{board_name}.kicad_pcb"
    pro = path.with_suffix(".kicad_pro")
    pro_text = pro.read_text()
    board = pcbnew.LoadBoard(str(path))
    hidden = place(board)
    pcbnew.SaveBoard(str(path), board)
    # SaveBoard перезаписывает проект настройками по умолчанию
    pro.write_text(pro_text)
    print(f"{path.name}: скрыто обозначений {len(hidden)} {hidden}")


if __name__ == "__main__":
    main(sys.argv[1])
