"""Минимальный парсер и сериализатор S-выражений KiCad."""
import re

_TOKEN = re.compile(r'\s*(?:(\()|(\))|"((?:[^"\\]|\\.)*)"|([^\s()"]+))', re.S)


class Q(str):
    """Строка, которая сериализуется в кавычках."""


def parse(text):
    stack = [[]]
    pos = 0
    n = len(text)
    while pos < n:
        m = _TOKEN.match(text, pos)
        if not m or m.end() == pos:
            if text[pos:].strip() == "":
                break
            raise ValueError(f"не удалось разобрать S-выражение около позиции {pos}")
        pos = m.end()
        if m.group(1):
            stack.append([])
        elif m.group(2):
            lst = stack.pop()
            stack[-1].append(lst)
        elif m.group(3) is not None:
            stack[-1].append(Q(m.group(3).replace('\\"', '"').replace("\\\\", "\\")))
        else:
            stack[-1].append(m.group(4))
    return stack[0][0]


def _atom(x):
    if isinstance(x, Q):
        return '"' + x.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
    if isinstance(x, float):
        s = f"{x:.4f}".rstrip("0").rstrip(".")
        return "0" if s in ("-0", "") else s
    return str(x)


def dump(x, indent=0):
    if not isinstance(x, list):
        return _atom(x)
    if all(not isinstance(e, list) for e in x):
        return "(" + " ".join(_atom(e) for e in x) + ")"
    tab = "\t" * (indent + 1)
    head = []
    rest = []
    for e in x:
        if isinstance(e, list) or rest:
            rest.append(e)
        else:
            head.append(e)
    out = "(" + " ".join(_atom(e) for e in head)
    for e in rest:
        out += "\n" + tab + dump(e, indent + 1)
    return out + "\n" + "\t" * indent + ")"


def find(node, key):
    """Первый дочерний список с заданным именем."""
    for e in node:
        if isinstance(e, list) and e and e[0] == key:
            return e
    return None


def find_all(node, key):
    return [e for e in node if isinstance(e, list) and e and e[0] == key]
