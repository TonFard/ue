"""Extract ARC9 (MW2019) Lua weapon definitions into JSON + CSV.

The Lua files are GMod SWEP tables. This is not a Lua interpreter: it reads the flat
`SWEP.<Field> = <expr>` assignments, evaluates simple arithmetic, and pulls the fire
mode list out of the `SWEP.Firemodes = { ... }` block.

usage:
  python -I arc9_lua_import.py <lua_weapons_dir> <out_dir>
"""
import ast
import json
import os
import re
import sys

HU_TO_M = 0.0254  # 1 hammer unit = 1 inch

# fields we care about, and whether they are numbers
FIELDS = [
    "PrintName", "Class", "Category", "DamageMax", "DamageMin", "RangeMin", "RangeMax",
    "RPM", "ClipSize", "Recoil", "RecoilKick", "Spread", "ViewModel", "WorldModel",
]

ASSIGN = re.compile(r"^\s*SWEP\.(\w+)\s*=\s*(.*)$")
STRING = re.compile(r'"([^"]*)"|\'([^\']*)\'')

SAFE = re.compile(r"^[0-9eE+\-*/(). \t]+$")


def strip_comment(line):
    out, quote = [], None
    for ch in line:
        if quote:
            out.append(ch)
            if ch == quote:
                quote = None
            continue
        if ch in "\"'":
            quote = ch
        if ch == "-" and out and out[-1] == "-":
            out.pop()
            break
        out.append(ch)
    return "".join(out)


def eval_number(expr):
    """Evaluate a Lua numeric expression (only + - * / parens and known constants)."""
    e = expr.strip()
    if not e:
        return None
    e = re.sub(r"ARC9\.HUToM", repr(HU_TO_M), e)
    e = re.sub(r"ARC9\.MToHU", repr(1.0 / HU_TO_M), e)
    e = re.sub(r"\bmath\.(?:Round|Floor|Ceil|Abs|Min|Max)\b", "", e)
    e = e.strip()
    if not SAFE.match(e):
        return None
    try:
        v = ast.literal_eval(e) if re.match(r"^[-+]?\d*\.?\d+([eE][-+]?\d+)?$", e) else _arith(e)
        return float(v)
    except Exception:
        return None


def _arith(e):
    # tighten the expression to a Python AST and walk it, refusing anything but math
    tree = ast.parse(e, mode="eval")

    def walk(n):
        if isinstance(n, ast.Expression):
            return walk(n.body)
        if isinstance(n, ast.Constant) and isinstance(n.value, (int, float)):
            return n.value
        if isinstance(n, ast.UnaryOp) and isinstance(n.op, (ast.USub, ast.UAdd)):
            v = walk(n.operand)
            return -v if isinstance(n.op, ast.USub) else v
        if isinstance(n, ast.BinOp):
            a, b = walk(n.left), walk(n.right)
            if isinstance(n.op, ast.Add):
                return a + b
            if isinstance(n.op, ast.Sub):
                return a - b
            if isinstance(n.op, ast.Mult):
                return a * b
            if isinstance(n.op, ast.Div):
                return a / b
        raise ValueError("unsafe")

    return walk(tree)


def read_text(path):
    with open(path, "rb") as fh:
        raw = fh.read()
    for enc in ("utf-8-sig", "utf-8", "latin-1"):
        try:
            return raw.decode(enc)
        except UnicodeDecodeError:
            continue
    return raw.decode("latin-1", "replace")


def parse_weapon(path):
    lines = [strip_comment(l) for l in read_text(path).splitlines()]
    raw = {}
    for i, line in enumerate(lines):
        m = ASSIGN.match(line)
        if not m:
            continue
        name, value = m.group(1), m.group(2).strip()
        if name in FIELDS:
            raw.setdefault(name, value)

    row = {}
    # display name: prefer the "or \"...\"" fallback, then a plain string
    pn = raw.get("PrintName", "")
    if " or " in pn:
        pn = pn.split(" or ", 1)[1]
    sm = STRING.search(pn)
    row["DisplayName"] = (sm.group(1) or sm.group(2)) if sm else pn.strip()

    for key in ("Class", "Category"):
        v = raw.get(key, "")
        if " or " in v:
            v = v.split(" or ", 1)[1]
        sm = STRING.search(v)
        row[key] = (sm.group(1) or sm.group(2)) if sm else v.strip()

    for key in ("ViewModel", "WorldModel"):
        sm = STRING.search(raw.get(key, ""))
        row[key] = (sm.group(1) or sm.group(2)) if sm else ""

    for key in ("DamageMax", "DamageMin", "RPM", "ClipSize", "Recoil", "RecoilKick", "Spread"):
        row[key] = eval_number(raw.get(key, ""))

    # ranges are written as `<meters> / ARC9.HUToM` -> hammer units
    for key in ("RangeMin", "RangeMax"):
        units = eval_number(raw.get(key, ""))
        row[key + "_M"] = round(units * HU_TO_M, 2) if units is not None else None

    # fire modes: every `Mode = N` inside the Firemodes table
    modes = []
    in_block = False
    depth = 0
    for line in lines:
        if not in_block:
            if re.match(r"^\s*SWEP\.Firemodes\s*=\s*\{", line):
                in_block = True
                depth = line.count("{") - line.count("}")
                if depth <= 0:
                    break
            continue
        depth += line.count("{") - line.count("}")
        m = re.match(r"^\s*Mode\s*=\s*(-?\d+)", line)
        if m:
            modes.append(int(m.group(1)))
        if depth <= 0:
            break
    row["FireModes"] = ";".join(str(m) for m in modes)

    row["ClipSize"] = int(row["ClipSize"]) if row["ClipSize"] is not None else None
    return row


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 1
    src, out_dir = sys.argv[1], sys.argv[2]
    os.makedirs(out_dir, exist_ok=True)

    rows = {}
    for name in sorted(os.listdir(src)):
        if not name.endswith(".lua") or name in ("arc9_cod2019_base.lua", "arc9_cod2019_base_nade.lua"):
            continue
        row = parse_weapon(os.path.join(src, name))
        row["Asset"] = name[:-4]
        row["Type"] = name[:-4].split("_")[2] if len(name[:-4].split("_")) > 2 else ""
        rows[row["Asset"]] = row

    with open(os.path.join(out_dir, "arc9_weapons.json"), "w", encoding="utf-8") as fh:
        json.dump(rows, fh, ensure_ascii=False, indent=1, sort_keys=True)

    cols = ["Asset", "Type", "DisplayName", "Class", "Category", "DamageMax", "DamageMin",
            "RangeMin_M", "RangeMax_M", "RPM", "ClipSize", "Recoil", "RecoilKick", "Spread",
            "FireModes", "ViewModel", "WorldModel"]

    def cell(v):
        if v is None:
            return ""
        s = str(v)
        return '"' + s.replace('"', "'") + '"' if ("," in s or '"' in s) else s

    with open(os.path.join(out_dir, "arc9_weapons.csv"), "w", encoding="utf-8", newline="\n") as fh:
        fh.write(",".join(cols) + "\n")
        for key in sorted(rows):
            fh.write(",".join(cell(rows[key].get(c)) for c in cols) + "\n")

    print("weapons: %d" % len(rows))
    print("no damage: %d" % sum(1 for r in rows.values() if r["DamageMax"] is None))
    print("no rpm: %d" % sum(1 for r in rows.values() if r["RPM"] is None))
    print("no clip: %d" % sum(1 for r in rows.values() if r["ClipSize"] is None))
    print("no firemodes: %d" % sum(1 for r in rows.values() if not r["FireModes"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
