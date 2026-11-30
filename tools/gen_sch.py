"""Генерация .kicad_sch из design.py на символах стандартных библиотек KiCad.

Каждый подключённый вывод получает короткий провод и метку цепи (для GND/+3V3/VCC —
символ питания). Неподключённые выводы помечаются no-connect. Детали раскладываются
по листу блоками в порядке групп из design.py.

Запуск: python3 gen_sch.py main|sec
"""
import json
import sys
import uuid
from pathlib import Path

import design
from sexpr import Q, dump, find, find_all, parse

ROOT = Path(__file__).resolve().parent.parent
SYMDIR = Path("/Applications/KiCad/KiCad.app/Contents/SharedSupport/symbols")
POWER_SYMBOLS = {"GND": "power:GND", "+3V3": "power:+3V3", "VCC": "power:VCC"}
GRID = 2.54
STUB = 2.54
PAPER_W, PAPER_H = 594.0, 420.0  # A2
MARGIN_X, MARGIN_TOP, MARGIN_BOTTOM = 15.0, 15.0, 10.0

_lib_cache = {}


def uid():
    return Q(str(uuid.uuid4()))


def symbol_uuid(board, ref):
    """Детерминированный UUID символа: по нему плата связывается со схемой."""
    return str(uuid.uuid5(uuid.NAMESPACE_URL, f"cube/{board}/{ref}"))


def root_uuid(board):
    return str(uuid.uuid5(uuid.NAMESPACE_URL, f"cube/{board}"))


def snap(v):
    return round(round(v / GRID) * GRID, 4)


def load_lib(name):
    if name not in _lib_cache:
        tree = parse((SYMDIR / f"{name}.kicad_sym").read_text())
        _lib_cache[name] = {s[1]: s for s in find_all(tree, "symbol")}
    return _lib_cache[name]


def flatten(lib_id):
    """Определение символа для lib_symbols схемы; производные (extends) разворачиваются."""
    lib, name = lib_id.split(":")
    syms = load_lib(lib)
    sym = syms[name]
    ext = find(sym, "extends")
    if not ext:
        out = [e for e in sym]
        out[1] = Q(lib_id)
        return out
    base = flatten(f"{lib}:{ext[1]}")
    own_props = {p[1]: p for p in find_all(sym, "property")}
    out = []
    for e in base:
        if isinstance(e, list) and e and e[0] == "property" and e[1] in own_props:
            out.append(own_props.pop(e[1]))
        elif isinstance(e, list) and e and e[0] == "symbol":
            sub = list(e)
            sub[1] = Q(sub[1].replace(ext[1] + "_", name + "_", 1))
            out.append(sub)
        else:
            out.append(e)
    out[1] = Q(lib_id)
    # свойства, которых нет у базового символа, вставляем перед вложенными символами
    idx = next(i for i, e in enumerate(out) if isinstance(e, list) and e[0] == "symbol")
    for p in own_props.values():
        out.insert(idx, p)
    return out


def pins_of(symdef):
    """Выводы символа: номер -> (x, y, угол, тип, скрыт) в координатах символа (ось Y вверх)."""
    pins = {}
    for sub in find_all(symdef, "symbol"):
        for p in find_all(sub, "pin"):
            at = find(p, "at")
            num = find(p, "number")[1]
            hidden = any(isinstance(e, list) and e[0] == "hide" and e[1] == "yes" for e in p)
            pins[str(num)] = (float(at[1]), float(at[2]), int(float(at[3])), p[1], hidden)
    return pins


# Направление «наружу» от вывода: угол вывода указывает от точки подключения к корпусу.
OUT_DIR = {0: (-1, 0), 90: (0, 1), 180: (1, 0), 270: (0, -1)}  # в экранных координатах (Y вниз)
DIR_ANGLE = {(1, 0): 0, (0, -1): 90, (-1, 0): 180, (0, 1): 270}  # экранное направление -> угол KiCad


def text_len(s):
    return 1.0 * len(s) + 2.0


class Sheet:
    def __init__(self, board):
        self.board = board
        self.cfg = design.BOARDS[board]
        self.root_uuid = root_uuid(board)
        self.items = []
        self.lib_symbols = {}
        self.pwr_n = 0
        self.flg_n = 0

    def symdef(self, lib_id):
        if lib_id not in self.lib_symbols:
            self.lib_symbols[lib_id] = flatten(lib_id)
        return self.lib_symbols[lib_id]

    def prop(self, name, value, x, y, hide=False, justify=None, angle=0):
        eff = ["effects", ["font", ["size", 1.27, 1.27]]]
        if justify:
            eff.append(["justify", justify])
        p = ["property", Q(name), Q(value), ["at", x, y, angle]]
        if hide:
            p.append(["hide", "yes"])
        p.append(eff)
        return p

    def instance(self, ref):
        return ["instances", ["project", Q(f"cube_{self.board}"),
                              ["path", Q("/" + self.root_uuid), ["reference", Q(ref)], ["unit", 1]]]]

    def add_symbol(self, lib_id, ref, value, x, y, angle=0, fp="", extra=None, in_bom=True,
                   ref_at=None, val_at=None, hide_ref=False, hide_val=False):
        sd = self.symdef(lib_id)
        sym_uid = uid() if ref.startswith("#") else Q(symbol_uuid(self.board, ref))
        s = ["symbol", ["lib_id", Q(lib_id)], ["at", x, y, angle], ["unit", 1], ["body_style", 1],
             ["exclude_from_sim", "no"], ["in_bom", "yes" if in_bom else "no"], ["on_board", "yes"],
             ["in_pos_files", "yes" if in_bom else "no"], ["dnp", "no"], ["uuid", sym_uid]]
        ra = ref_at or (x, y - 5)
        va = val_at or (x, y + 5)
        s.append(self.prop("Reference", ref, ra[0], ra[1], hide=hide_ref))
        s.append(self.prop("Value", value, va[0], va[1], hide=hide_val))
        s.append(self.prop("Footprint", fp, x, y, hide=True))
        ds = find_all(sd, "property")
        ds = next((p[2] for p in ds if p[1] == "Datasheet"), "")
        s.append(self.prop("Datasheet", ds, x, y, hide=True))
        for k, v in (extra or {}).items():
            s.append(self.prop(k, v, x, y, hide=True))
        for num in pins_of(sd):
            s.append(["pin", Q(num), ["uuid", uid()]])
        s.append(self.instance(ref))
        self.items.append(s)

    def wire(self, x1, y1, x2, y2):
        self.items.append(["wire", ["pts", ["xy", x1, y1], ["xy", x2, y2]],
                           ["stroke", ["width", 0], ["type", "default"]], ["uuid", uid()]])

    def label(self, net, x, y, d):
        ang = DIR_ANGLE[d]
        just = "right" if ang in (180, 270) else "left"
        self.items.append(["label", Q(net), ["at", x, y, ang],
                           ["effects", ["font", ["size", 1.27, 1.27]], ["justify", just, "bottom"]],
                           ["uuid", uid()]])

    def power(self, net, x, y, d):
        lib_id = POWER_SYMBOLS[net]
        default = 270 if net == "GND" else 90  # GND смотрит вниз, остальные вверх
        ang = (DIR_ANGLE[d] - default) % 360
        self.pwr_n += 1
        tx, ty = x + d[0] * 3.5, y + d[1] * 3.5
        self.add_symbol(lib_id, f"#PWR{self.pwr_n:03d}", net, x, y, ang,
                        ref_at=(x, y), val_at=(tx, ty), hide_ref=True)

    def flag(self, net, x, y):
        self.flg_n += 1
        self.add_symbol("power:PWR_FLAG", f"#FLG{self.flg_n:02d}", "PWR_FLAG", x, y, 0,
                        ref_at=(x, y - 4), val_at=(x, y - 5.5), hide_ref=True)
        self.wire(x, y, x, y + STUB)
        if net in POWER_SYMBOLS:
            self.power(net, x, y + STUB, (0, 1))
        else:
            self.label(net, x, y + STUB, (0, 1))

    def no_connect(self, x, y):
        self.items.append(["no_connect", ["at", x, y], ["uuid", uid()]])

    def text(self, s, x, y, size=2.0):
        self.items.append(["text", Q(s), ["exclude_from_sim", "no"], ["at", x, y, 0],
                           ["effects", ["font", ["size", size, size], ["bold", "yes"]],
                            ["justify", "left", "bottom"]], ["uuid", uid()]])

    # --- раскладка ---

    def footprint_box(self, p):
        """Габарит детали вместе с проводами и метками относительно точки привязки."""
        pins = pins_of(self.symdef(p["lib"]))
        xs, ys = [0.0], [0.0]
        for num, (px, py, ang, _t, _h) in pins.items():
            sx, sy = px, -py
            d = OUT_DIR[ang]
            net = p["pins"].get(num)
            ext = STUB + (6.0 if net in POWER_SYMBOLS else text_len(net) if net else 1.0)
            xs += [sx, sx + d[0] * ext]
            ys += [sy, sy + d[1] * ext]
        return min(xs) - 2, min(ys) - 7, max(xs) + 2, max(ys) + 7

    def place_part(self, p, x, y):
        sd = self.symdef(p["lib"])
        pins = pins_of(sd)
        extra = {"LCSC": p["lcsc"]} if p.get("lcsc") else {}
        x0, y0, x1, y1 = self.footprint_box(p)
        self.add_symbol(p["lib"], p["ref"], p["value"], x, y, 0, fp=p["fp"], extra=extra,
                        in_bom=p.get("in_bom", True),
                        ref_at=(x, y + y0 + 3), val_at=(x, y + y1 - 3))
        seen = {}
        for num, (px, py, ang, ptype, hidden) in sorted(pins.items()):
            sx, sy = round(x + px, 4), round(y - py, 4)
            net = p["pins"].get(num)
            key = (sx, sy)
            if key in seen:
                if seen[key] != net:
                    raise ValueError(f"{p['ref']}: выводы в одной точке на разных цепях ({seen[key]} / {net})")
                continue
            seen[key] = net
            if not net:
                if ptype != "no_connect":
                    self.no_connect(sx, sy)
                continue
            d = OUT_DIR[ang]
            ex, ey = round(sx + d[0] * STUB, 4), round(sy + d[1] * STUB, 4)
            self.wire(sx, sy, ex, ey)
            if net in POWER_SYMBOLS:
                self.power(net, ex, ey, d)
            else:
                self.label(net, ex, ey, d)

    def pack_group(self, group, width):
        """Раскладка деталей группы полками; возвращает [(деталь, dx, dy)], ширину и высоту блока."""
        placed, x, y, row_h, used_w = [], 0.0, 0.0, 0.0, 0.0
        for p in group:
            x0, y0, x1, y1 = self.footprint_box(p)
            w, h = x1 - x0, y1 - y0
            if x > 0 and x + w > width:
                x, y, row_h = 0.0, y + row_h + 2, 0.0
            placed.append((p, x - x0, y - y0))
            x += w + 2
            used_w = max(used_w, x)
            row_h = max(row_h, h)
        return placed, used_w, y + row_h

    def layout(self):
        parts = self.cfg["parts"]
        groups = {g[0]: g for g in self.cfg["groups"]}
        missing = [p["ref"] for p in parts if p["group"] not in groups]
        if missing:
            raise ValueError(f"детали без группы: {missing}")
        x, y, row_h = MARGIN_X, MARGIN_TOP, 0.0
        for gkey, gtitle, gwidth in self.cfg["groups"]:
            group = [p for p in parts if p["group"] == gkey]
            placed, w, h = self.pack_group(group, gwidth)
            h += 5
            if x > MARGIN_X and x + w > PAPER_W - MARGIN_X:
                x, y, row_h = MARGIN_X, y + row_h + 6, 0.0
            self.text(gtitle, snap(x), snap(y))
            for p, dx, dy in placed:
                self.place_part(p, snap(x + dx), snap(y + 5 + dy))
            x += w + 8
            row_h = max(row_h, h)
        y += row_h + 6
        x = MARGIN_X
        for net in self.cfg["flags"]:
            self.flag(net, snap(x), snap(y + 6))
            x += 20
        print(f"низ схемы: {y + 15:.1f} мм из {PAPER_H - MARGIN_BOTTOM:.0f}")
        if y + 15 > PAPER_H - MARGIN_BOTTOM:
            raise ValueError("схема не помещается на лист")

    def render(self):
        self.layout()
        sch = ["kicad_sch", ["version", 20260306], ["generator", Q("cube_gen_sch")],
               ["generator_version", Q("10.0")], ["uuid", Q(self.root_uuid)], ["paper", Q("A2")],
               ["title_block", ["title", Q(self.cfg["title"])], ["date", Q("2026-11-30")],
                ["rev", Q(self.cfg["rev"])], ["company", Q("Garage Production")]],
               ["lib_symbols"] + list(self.lib_symbols.values())]
        sch += self.items
        sch.append(["sheet_instances", ["path", Q("/"), ["page", Q("1")]]])
        return dump(sch) + "\n"


def write_project(board, out_dir):
    pro = out_dir / f"cube_{board}.kicad_pro"
    if not pro.exists():
        pro.write_text(json.dumps({"meta": {"filename": pro.name, "version": 3}}, indent=2))
    fp_table = out_dir / "fp-lib-table"
    fp_table.write_text('(fp_lib_table\n\t(version 7)\n\t(lib (name "Cube") (type "KiCad") '
                        '(uri "${KIPRJMOD}/../lib/Cube.pretty") (options "") (descr "Контакты граней кубика"))\n)\n')


def main(board):
    out_dir = ROOT / f"cube_{board}"
    out_dir.mkdir(exist_ok=True)
    write_project(board, out_dir)
    (out_dir / f"cube_{board}.kicad_sch").write_text(Sheet(board).render())


if __name__ == "__main__":
    main(sys.argv[1])
