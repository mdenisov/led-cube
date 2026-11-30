"""Автотрассировка платы через Freerouting: экспорт DSN -> freerouting -> импорт SES.

Запуск питоном KiCad: route.py main|sec [проходов]
"""

import re
import subprocess
import sys
from pathlib import Path

import pcbnew

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_pcb  # noqa: E402
import placement  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
JAVA = "/opt/homebrew/opt/openjdk/bin/java"
JAR = ROOT / "tools" / "bin" / "freerouting.jar"


STUB_START, STUB_LEN = 0.65, 1.6  # мм от центра краевого пина внутрь платы


def add_edge_stubs(pcb, plane_nets):
    """Залоченные отводы от краевых пинов внутрь платы.

    Центр полуотверстия лежит на контуре, и Freerouting не подводит к нему дорожки из-за
    зазора до края; к концу отвода внутри платы он подключается штатно.
    """
    x0, y0 = placement.ORIGIN
    x1, y1 = x0 + placement.SIZE, y0 + placement.SIZE
    for fp in pcb.GetFootprints():
        if str(fp.GetFPID().GetLibItemName()) != "EdgePin_1x01":
            continue
        pad = fp.Pads()[0]
        if pad.GetNetname() in plane_nets or not pad.GetNetname():
            continue  # такие пины подключает плоскость
        px, py = pcbnew.ToMM(pad.GetPosition().x), pcbnew.ToMM(pad.GetPosition().y)
        dx, dy = edge_dir(px, py)
        width = pcbnew.FromMM(0.4 if pad.GetNetname().lstrip("/") in build_pcb.POWER_NETS else 0.2)
        for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
            t = pcbnew.PCB_TRACK(pcb)
            # начало внутри площадки, но дальше зазора до края платы
            t.SetStart(pcbnew.VECTOR2I(pcbnew.FromMM(px + dx * STUB_START), pcbnew.FromMM(py + dy * STUB_START)))
            t.SetEnd(pcbnew.VECTOR2I(pcbnew.FromMM(px + dx * STUB_LEN), pcbnew.FromMM(py + dy * STUB_LEN)))
            t.SetWidth(width)
            t.SetLayer(layer)
            t.SetNet(pad.GetNet())
            t.SetLocked(True)
            if stub_conflicts(pcb, t):
                continue  # на этом слое отвод задевает чужую цепь
            pcb.Add(t)


def stub_conflicts(pcb, t, clearance=pcbnew.FromMM(0.16)):
    """Проверяет, не ближе ли отвод чем clearance к площадке другой цепи на том же слое."""
    for fp in pcb.GetFootprints():
        for pad in fp.Pads():
            if pad.GetNetCode() == t.GetNetCode() or not pad.IsOnLayer(t.GetLayer()):
                continue
            shape = pad.GetEffectivePolygon(t.GetLayer())
            seg = pcbnew.SEG(t.GetStart(), t.GetEnd())
            if shape.Collide(seg, t.GetWidth() // 2 + clearance):
                return True
    return False


def edge_dir(px, py):
    """Направление внутрь платы от ближайшей к краевому пину стороны контура."""
    x0, y0 = placement.ORIGIN
    x1, y1 = x0 + placement.SIZE, y0 + placement.SIZE
    edges = {(1, 0): abs(px - x0), (-1, 0): abs(px - x1), (0, 1): abs(py - y0), (0, -1): abs(py - y1)}
    return min(edges, key=edges.get)


def snap_edge_entries(pcb):
    """Переносит концы дорожек из центра краевого пина внутрь площадки, подальше от края."""
    n = 0
    for fp in pcb.GetFootprints():
        if str(fp.GetFPID().GetLibItemName()) != "EdgePin_1x01":
            continue
        pad = fp.Pads()[0]
        c = pad.GetPosition()
        px, py = pcbnew.ToMM(c.x), pcbnew.ToMM(c.y)
        dx, dy = edge_dir(px, py)
        inner = pcbnew.VECTOR2I(pcbnew.FromMM(px + dx * STUB_START), pcbnew.FromMM(py + dy * STUB_START))
        def near_edge(pt):
            # точка внутри площадки, но ближе к краю, чем вход отвода
            if not pad.HitTest(pt, 0):
                return False
            depth = (pcbnew.ToMM(pt.x) - px) * dx + (pcbnew.ToMM(pt.y) - py) * dy
            return depth < STUB_START - 0.001

        def pull_in(a, b):
            """Сдвигает конец a вдоль самой дорожки к b до нужной глубины; иначе — во вход отвода."""
            ax, ay, bx, by = map(pcbnew.ToMM, (a.x, a.y, b.x, b.y))
            da = (ax - px) * dx + (ay - py) * dy
            db = (bx - px) * dx + (by - py) * dy
            if db - da > 1e-6:
                k = (STUB_START - da) / (db - da)
                if 0 < k < 1:
                    pt = pcbnew.VECTOR2I(pcbnew.FromMM(ax + (bx - ax) * k), pcbnew.FromMM(ay + (by - ay) * k))
                    if pad.HitTest(pt, 0):
                        return pt
            return inner

        for t in pcb.GetTracks():
            if t.GetClass() != "PCB_TRACK" or t.GetNetCode() != pad.GetNetCode():
                continue
            if near_edge(t.GetStart()):
                t.SetStart(pull_in(t.GetStart(), t.GetEnd()))
                n += 1
            if near_edge(t.GetEnd()):
                t.SetEnd(pull_in(t.GetEnd(), t.GetStart()))
                n += 1
    print(f"входов в краевые пины перенесено: {n}")


def trim_stubs(pcb):
    """Укорачивает отводы краевых пинов до дальней точки подключения, неиспользованные удаляет.

    Freerouting может подключиться к середине отвода, тогда его хвост висит.
    """
    tracks = list(pcb.GetTracks())
    trimmed, dead = 0, []
    for t in [t for t in tracks if t.IsLocked() and t.GetClass() == "PCB_TRACK"]:
        hits = []
        for o in tracks:
            if o is t or o.GetNetCode() != t.GetNetCode() or o.IsLocked():
                continue
            if o.GetClass() == "PCB_VIA":
                pts = [o.GetPosition()]
            elif o.GetLayer() == t.GetLayer():
                pts = [o.GetStart(), o.GetEnd()]
            else:
                continue
            hits += [p for p in pts if t.HitTest(p, 0)]
        far = max(hits, key=lambda p: (p - t.GetStart()).EuclideanNorm()) if hits else None
        if far is None or far == t.GetStart():
            dead.append(t)
            continue
        if far != t.GetEnd():
            t.SetEnd(far)
            trimmed += 1
    for t in dead:
        pcb.Delete(t)
    print(f"отводы: укорочено {trimmed}, удалено {len(dead)}")


def drop_dangling(pcb):
    """Итеративно удаляет незалоченные дорожки с висящим концом (хвосты SES)."""
    total = 0
    while True:
        pcb.BuildConnectivity()
        conn = pcb.GetConnectivity()
        dead = [t for t in pcb.GetTracks()
                if t.GetClass() == "PCB_TRACK" and not t.IsLocked() and conn.TestTrackEndpointDangling(t, False)]
        if not dead:
            break
        for t in dead:
            pcb.Delete(t)
        total += len(dead)
    print(f"удалено висящих дорожек: {total}")


def drop_micro_segments(pcb, limit=pcbnew.FromMM(0.005)):
    """Убирает сегменты-артефакты округления SES, перенося на их конец соседние дорожки."""
    n = 0
    for t in list(pcb.GetTracks()):
        if t.GetClass() != "PCB_TRACK" or t.IsLocked() or t.GetLength() > limit:
            continue
        a, b = t.GetStart(), t.GetEnd()
        for o in pcb.GetTracks():
            if o is t or o.GetClass() != "PCB_TRACK" or o.GetLayer() != t.GetLayer() or o.GetNetCode() != t.GetNetCode():
                continue
            if o.GetStart() == a:
                o.SetStart(b)
            if o.GetEnd() == a:
                o.SetEnd(b)
        pcb.Delete(t)
        n += 1
    print(f"удалено микросегментов: {n}")


def widen_thin_tracks(pcb, minimum=pcbnew.FromMM(0.15)):
    """Расширяет до минимума дорожки, которые Freerouting сузил у площадок."""
    n = 0
    for t in pcb.GetTracks():
        if t.GetClass() == "PCB_TRACK" and t.GetWidth() < minimum:
            t.SetWidth(minimum)
            n += 1
    print(f"расширено узких дорожек: {n}")


EDGE_KEEPOUT = 0.45  # мм: правило JLCPCB медь-край 0.3 мм плюс запас на округление Freerouting


def inset_polygon(pts, d):
    """Сдвигает выпуклый многоугольник внутрь на d (вершины по часовой или против)."""
    n = len(pts)
    area = sum(pts[i][0] * pts[(i + 1) % n][1] - pts[(i + 1) % n][0] * pts[i][1] for i in range(n))
    sign = 1 if area > 0 else -1
    lines = []
    for i in range(n):
        (x1, y1), (x2, y2) = pts[i], pts[(i + 1) % n]
        dx, dy = x2 - x1, y2 - y1
        ln = (dx * dx + dy * dy) ** 0.5
        nx, ny = -dy / ln * sign, dx / ln * sign
        lines.append(((x1 + nx * d, y1 + ny * d), (dx, dy)))
    out = []
    for i in range(n):
        (p1, d1), (p2, d2) = lines[i - 1], lines[i]
        det = d1[0] * d2[1] - d1[1] * d2[0]
        t = ((p2[0] - p1[0]) * d2[1] - (p2[1] - p1[1]) * d2[0]) / det
        out.append((p1[0] + d1[0] * t, p1[1] + d1[1] * t))
    return out


def tune_dsn(dsn, board):
    """Правки DSN под правила платы."""
    text = dsn.read_text()
    # зазор между переходами: отверстия 0.3 мм не ближе 0.5 мм по краям
    text = text.replace("(clearance 37.5 (type smd_smd))",
                        "(clearance 37.5 (type smd_smd))\n      (clearance 200 (type via_via))", 1)
    # переход 0.65 мм вместо 0.6: при зазоре 0.15 мм отверстия 0.3 мм оказываются не ближе 0.5 мм
    for layer in ("F.Cu", "B.Cu"):
        text = text.replace(f"(shape (circle {layer} 600))", f"(shape (circle {layer} 650))")
    if board == "main":
        # на основной плате дорожки режут заливку на островки — GND разводим явно, заливки остаются поверх
        text = re.sub(r"\s*\(plane GND \(polygon [FB]\.Cu[^)]*\)\)", "", text)
    dsn.write_text(text)


def shrink_dsn_boundary(dsn):
    """Сужает контур трассировки в DSN: Freerouting не держит зазор до края платы."""
    text = dsn.read_text()
    m = re.search(r"\(boundary\s*\(path pcb 0 ([-\d.\s]+)\)\s*\)", text)
    nums = [float(v) for v in m.group(1).split()]
    pts = list(zip(nums[0::2], nums[1::2]))[:-1]
    um = EDGE_KEEPOUT * 1000
    new = inset_polygon(pts, um)
    new.append(new[0])
    path = "  ".join(f"{x:.1f} {y:.1f}" for x, y in new)
    text = text[:m.start(1)] + path + text[m.end(1):]
    dsn.write_text(text)


def main(board, passes):
    pcb_path = ROOT / f"cube_{board}" / f"cube_{board}.kicad_pcb"
    work = ROOT / "build" / "route"
    work.mkdir(parents=True, exist_ok=True)
    dsn, ses = work / f"{board}.dsn", work / f"{board}.ses"

    pcb = pcbnew.LoadBoard(str(pcb_path))
    # перед экспортом удаляем старые дорожки и переходы, чтобы трассировка была воспроизводимой
    for t in list(pcb.GetTracks()):
        pcb.Delete(t)
    # на основной плате GND разводится явно (см. tune_dsn), на вспомогательной — плоскостями
    add_edge_stubs(pcb, set() if board == "main" else {z.GetNetname() for z in pcb.Zones()})
    if not pcbnew.ExportSpecctraDSN(pcb, str(dsn)):
        raise SystemExit("не удалось экспортировать DSN")
    shrink_dsn_boundary(dsn)
    tune_dsn(dsn, board)

    ses.unlink(missing_ok=True)
    cmd = [JAVA, "-jar", str(JAR), "-de", str(dsn), "-do", str(ses), "-mp", str(passes),
           "--gui.enabled=false"]
    subprocess.run(cmd, check=True)
    if not ses.exists():
        raise SystemExit("freerouting не создал SES")

    if not pcbnew.ImportSpecctraSES(pcb, str(ses)):
        raise SystemExit("не удалось импортировать SES")
    drop_micro_segments(pcb)
    widen_thin_tracks(pcb)
    snap_edge_entries(pcb)
    trim_stubs(pcb)
    drop_dangling(pcb)
    filler = pcbnew.ZONE_FILLER(pcb)
    filler.Fill(pcb.Zones())
    # pcbnew при сохранении перезаписывает .kicad_pro настройками по умолчанию — возвращаем наши правила
    pro = pcb_path.with_suffix(".kicad_pro")
    pro_text = pro.read_text()
    pcb.Save(str(pcb_path))
    pro.write_text(pro_text)
    print(f"разведено: {pcb_path} ({len(pcb.GetTracks())} сегментов и переходов)")


if __name__ == "__main__":
    main(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 30)
