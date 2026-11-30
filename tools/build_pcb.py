"""Сборка платы из design.py и placement.py (запускать Python из KiCad).

Создаёт cube_<board>.kicad_pcb: контур, детали со связью со схемой, цепи, правила JLCPCB,
заливки GND с обеих сторон. Разводку не трогает — её делает route.py.

Запуск: $KPY build_pcb.py main|sec
"""
import json
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

import pcbnew

sys.path.insert(0, str(Path(__file__).resolve().parent))
import design  # noqa: E402
from gen_sch import root_uuid, symbol_uuid  # noqa: E402
from placement import CHAMFER, ORIGIN, PLACEMENT, SIZE  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
CLI = "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli"
FPDIR = Path("/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints")
TEMPLATE_PRO = Path("/Applications/KiCad/KiCad.app/Contents/SharedSupport/template/kicad.kicad_pro")

POWER_NETS = ["VCC", "VIN", "VBAT", "BAT", "LED_VCC", "GND"]

RULES = {
    "min_clearance": 0.15,
    "min_track_width": 0.15,
    "min_via_diameter": 0.6,
    "min_through_hole_diameter": 0.3,
    "min_via_annular_width": 0.15,
    "min_hole_clearance": 0.25,
    "min_hole_to_hole": 0.5,
    "min_copper_edge_clearance": 0.3,
    "min_silk_clearance": 0.0,
    "min_text_height": 0.8,
    "min_text_thickness": 0.15,
    "solder_mask_min_width": 0.0,
    "min_connection": 0.15,
}


def sch_netlist(board_name):
    """Цепи и поля из схемы: {ref: {pin: net}}, {ref: {field: value}}."""
    sch = ROOT / f"cube_{board_name}" / f"cube_{board_name}.kicad_sch"
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp) / "net.xml"
        subprocess.run([CLI, "sch", "export", "netlist", "--format", "kicadxml", "-o", str(out), str(sch)],
                       check=True, capture_output=True)
        root = ET.parse(out).getroot()
    pins = {}
    for n in root.iter("net"):
        name = n.get("name")
        for node in n.iter("node"):
            pins.setdefault(node.get("ref"), {})[node.get("pin")] = name.replace("/", "{slash}") if name.startswith("unconnected-") else name
    fields = {}
    for c in root.iter("comp"):
        f = {x.get("name"): (x.text or "") for x in c.iter("field")}
        f["Datasheet"] = c.findtext("datasheet") or f.get("Datasheet", "")
        f["Description"] = c.findtext("description") or f.get("Description", "")
        fields[c.get("ref")] = f
    return pins, fields


def mm(v):
    return pcbnew.FromMM(v)


def pt(x, y):
    return pcbnew.VECTOR2I(mm(ORIGIN[0] + x), mm(ORIGIN[1] + y))


def outline_points():
    s, c = SIZE, CHAMFER
    return [(c, 0), (s - c, 0), (s, c), (s, s - c), (s - c, s), (c, s), (0, s - c), (0, c)]


def add_outline(board):
    pts = outline_points()
    for i, a in enumerate(pts):
        b = pts[(i + 1) % len(pts)]
        seg = pcbnew.PCB_SHAPE(board)
        seg.SetShape(pcbnew.SHAPE_T_SEGMENT)
        seg.SetStart(pt(*a))
        seg.SetEnd(pt(*b))
        seg.SetLayer(pcbnew.Edge_Cuts)
        seg.SetWidth(mm(0.1))
        board.Add(seg)


# Заливки по платам: на вспомогательной плате F.Cu почти пуст, поэтому там плоскость VCC,
# питающая светодиоды через переходные отверстия, а на B.Cu — GND.
ZONES = {
    "main": [(pcbnew.F_Cu, "GND"), (pcbnew.B_Cu, "GND")],
    "sec": [(pcbnew.F_Cu, "VCC"), (pcbnew.B_Cu, "GND")],
}


def add_zone(board, layer, net):
    z = pcbnew.ZONE(board)
    z.SetLayer(layer)
    z.SetNet(net)
    z.SetIsRuleArea(False)
    z.SetLocalClearance(mm(0.2))
    z.SetMinThickness(mm(0.2))
    z.SetThermalReliefGap(mm(0.2))
    z.SetThermalReliefSpokeWidth(mm(0.25))
    # сплошное подключение: на плате 30×30 мм заливка рвётся дорожками на островки,
    # и спицы терморазгрузки попадают в них; тепловой массы для пайки немного
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    poly = z.Outline()
    poly.NewOutline()
    for x, y in outline_points():
        poly.Append(mm(ORIGIN[0] + x), mm(ORIGIN[1] + y))
    z.SetAssignedPriority(0)
    board.Add(z)


def load_fp(fpid):
    lib, name = fpid.split(":")
    path = ROOT / "lib" / f"{lib}.pretty" if lib == "Cube" else FPDIR / f"{lib}.pretty"
    fp = pcbnew.FootprintLoad(str(path), name)
    if fp is None:
        raise ValueError(f"не найдено посадочное место {fpid}")
    fp.SetFPIDAsString(fpid)
    return fp


def write_project(board_name, pcb_path):
    pro_path = pcb_path.with_suffix(".kicad_pro")
    pro = json.loads(TEMPLATE_PRO.read_text())
    old = json.loads(pro_path.read_text()) if pro_path.exists() else {}
    for k in ("schematic", "sheets", "erc"):
        if k in old:
            pro[k] = old[k]
    pro["meta"]["filename"] = pro_path.name
    ds = pro["board"]["design_settings"]
    ds["rules"] = RULES
    ds["track_widths"] = [0.0, 0.2, 0.3, 0.4, 0.5]
    ds["via_dimensions"] = [{"diameter": 0.0, "drill": 0.0}, {"diameter": 0.6, "drill": 0.3}]
    ds["rule_severities"] = {"lib_footprint_mismatch": "ignore", "lib_footprint_issues": "ignore"}
    base = {"bus_width": 12, "diff_pair_gap": 0.25, "diff_pair_via_gap": 0.25, "diff_pair_width": 0.2,
            "line_style": 0, "microvia_diameter": 0.3, "microvia_drill": 0.1, "wire_width": 6,
            "pcb_color": "rgba(0, 0, 0, 0.000)", "schematic_color": "rgba(0, 0, 0, 0.000)",
            "via_diameter": 0.6, "via_drill": 0.3, "priority": 2147483647}
    pro["net_settings"] = {
        "classes": [
            dict(base, name="Default", clearance=0.15, track_width=0.2),
            dict(base, name="Power", clearance=0.15, track_width=0.4, priority=0),
        ],
        "meta": {"version": 4},
        "net_colors": None,
        "netclass_assignments": None,
        "netclass_patterns": [{"netclass": "Power", "pattern": n} for n in POWER_NETS]
        + [{"netclass": "Power", "pattern": "/" + n} for n in POWER_NETS],
    }
    pro_path.write_text(json.dumps(pro, indent=2, ensure_ascii=False))


def main(board_name):
    cfg = design.BOARDS[board_name]
    place = PLACEMENT[board_name]
    out_dir = ROOT / f"cube_{board_name}"
    pcb_path = out_dir / f"cube_{board_name}.kicad_pcb"
    write_project(board_name, pcb_path)

    board = pcbnew.CreateEmptyBoard()
    board.SetCopperLayerCount(2)
    tb = board.GetTitleBlock()
    tb.SetTitle(cfg["title"])
    tb.SetRevision(cfg["rev"])
    tb.SetDate("2026-11-30")
    tb.SetCompany("Garage Production")

    nets = {}

    def net(name):
        if name not in nets:
            ni = pcbnew.NETINFO_ITEM(board, name)
            board.Add(ni)
            nets[name] = ni
        return nets[name]

    missing = [p["ref"] for p in cfg["parts"] if p["ref"] not in place]
    if missing:
        raise ValueError(f"нет координат для: {missing}")

    sch_pins, sch_fields = sch_netlist(board_name)
    rid = root_uuid(board_name)
    for p in cfg["parts"]:
        fp = load_fp(p["fp"])
        fp.SetReference(p["ref"])
        fp.SetValue(p["value"])
        fp.SetPath(pcbnew.KIID_PATH(f"/{rid}/{symbol_uuid(board_name, p['ref'])}"))
        fp.SetSheetname("/")
        fp.SetSheetfile(f"cube_{board_name}.kicad_sch")
        for k in ("Datasheet", "Description", "LCSC"):
            v = sch_fields.get(p["ref"], {}).get(k, "")
            if v or k != "LCSC":
                fp.SetField(k, v)
                fld = fp.GetField(k)
                if fld:
                    fld.SetVisible(False)
        if not p.get("in_bom", True):
            fp.SetExcludedFromBOM(True)
            fp.SetExcludedFromPosFiles(True)
        x, y, rot, side = place[p["ref"]]
        board.Add(fp)
        if side == "B":
            fp.Flip(fp.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        fp.SetOrientationDegrees(rot)
        fp.SetPosition(pt(x, y))
        for pad in fp.Pads():
            want = p["pins"].get(pad.GetNumber())
            n = sch_pins.get(p["ref"], {}).get(pad.GetNumber())
            if n and not n.startswith("unconnected-") and n.lstrip("/") != want:
                raise ValueError(f"{p['ref']}.{pad.GetNumber()}: схема {n}, design.py {want}")
            if n:
                pad.SetNet(net(n))
        if p["fp"].startswith("Cube:") or p["ref"].startswith("WS") or p["ref"] == "J14":
            fp.SetLocked(True)

    add_outline(board)
    for layer, zone_net in ZONES[board_name]:
        add_zone(board, layer, net(zone_net))
    board.BuildConnectivity()
    pcbnew.SaveBoard(str(pcb_path), board)
    # SaveBoard перезаписывает .kicad_pro настройками по умолчанию — пишем проект после него
    write_project(board_name, pcb_path)
    # проект собран из шаблона старой схемы (version 1); GUI KiCad 10 при миграции такого файла
    # теряет классы цепей и правила, поэтому пересохраняем его через pcbnew в родном формате
    pcbnew.SaveBoard(str(pcb_path), pcbnew.LoadBoard(str(pcb_path)))
    print(f"сохранено: {pcb_path} ({len(cfg['parts'])} деталей, {len(nets)} цепей)")


if __name__ == "__main__":
    main(sys.argv[1])
