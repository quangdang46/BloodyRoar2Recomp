#!/usr/bin/env python3
"""tree_map.py — emit the full clean-source/function coverage map.

Outputs:
  docs/project/tree_map.json  — machine-readable inventory + every remaining
                                clean_cps.map row.
  docs/project/TREE_MAP.md    — human-readable tree/coverage map.

Metrics are derived from source, not gameplay:
  - game/*.c function definitions and LOC
  - game/clean_cps.map rows still routed to CPS/CPS-continuation bodies
  - game/renames.map, game/fnmap.c, src/clean_table.c, generated dispatch
  - docs/progress.json-style done/todo units via tools/progress.py
"""
import json
import re
import subprocess
import sys
from collections import Counter, defaultdict
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GAME = ROOT / "game"
DOCS = ROOT / "docs" / "project"
OUT_JSON = DOCS / "tree_map.json"
OUT_MD = DOCS / "TREE_MAP.md"

sys.path.insert(0, str(ROOT / "tools"))
import progress  # noqa: E402

SKIP_FILES = {"fnmap.c", "selftest.c"}
TRANSLITERATION_RE = re.compile(r"(w\d+_e\d+|cps_clean|cd_irq_probe|gen_)")
FN_DEF = progress.FN_DEF
STRIP_COMMENTS = progress.STRIP_COMMENTS
CPS_NAME = progress.CPS_NAME
DELEGATE = progress.DELEGATE


def band_of(addr):
    return f"0x{(addr >> 16) & 0xFFFF:04X}xxxx"


def parse_clean_cps_map():
    rows = []
    path = GAME / "clean_cps.map"
    if not path.is_file():
        return rows
    for line in path.read_text(errors="ignore").splitlines():
        parts = line.split()
        if len(parts) < 2 or line.lstrip().startswith("#"):
            continue
        try:
            addr = int(parts[0], 16)
        except ValueError:
            continue
        rows.append({"addr": addr, "symbol": parts[1]})
    return rows


def parse_renames():
    entries = []
    path = GAME / "renames.map"
    if not path.is_file():
        return entries
    for line in path.read_text(errors="ignore").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split()
        if len(parts) >= 2:
            try:
                entries.append({"addr": int(parts[0], 16), "name": parts[1]})
            except ValueError:
                continue
    return entries


def count_fnmap_entries():
    text = (GAME / "fnmap.c").read_text(errors="ignore")
    return len(re.findall(r"\{\s*0x[0-9a-fA-F]+\s*,", text))


def count_clean_wrappers():
    text = (ROOT / "src" / "clean_table.c").read_text(errors="ignore")
    return len(re.findall(r"static\s+\w+\s+wrap_[0-9a-fA-F]+\s*\(CPUState\s*\*cpu\)", text))


def generated_dispatch_stats():
    text = (ROOT / "generated" / "SLES_017.22_dispatch.c").read_text(errors="ignore")
    funcs = {m.group(1).lower() for m in re.finditer(r"br2eu_func_([0-9a-fA-F]+)", text)}
    aliases = {m.group(1).lower() for m in re.finditer(r"br2eu_psx_alias_body_([0-9a-fA-F]+)", text)}
    cases = len(re.findall(r"case\s+0x[0-9a-fA-F]+u?\s*:", text))
    return {
        "br2eu_func_unique": len(funcs),
        "alias_body_unique": len(aliases),
        "dispatch_case_labels": cases,
    }


def scan_game_files():
    symbols = {}
    files = []
    for path in sorted(GAME.glob("*.c")):
        if path.name in SKIP_FILES:
            continue
        text = path.read_text(errors="ignore")
        funcs = []
        for name, body in progress.fn_bodies(text):
            code = STRIP_COMMENTS.sub("", body)
            funcs.append({
                "name": name,
                "cps_name": bool(CPS_NAME.search(name)),
                "transliteration_file": bool(TRANSLITERATION_RE.search(path.name)),
                "delegate": bool(DELEGATE.search(code)),
            })
            symbols[name] = path.name
        files.append({
            "file": path.name,
            "stem": path.stem,
            "loc": text.count("\n") + 1,
            "functions": funcs,
        })
    return files, symbols


def span(addrs):
    if not addrs:
        return ""
    return f"0x{min(addrs):08X}-0x{max(addrs):08X}"


def build():
    coverage = progress.collect()
    progress_by_stem = {g["name"]: g for g in coverage["groups"]}
    rows = parse_clean_cps_map()
    files, symbol_file = scan_game_files()
    renames = parse_renames()

    for row in rows:
        row["file"] = symbol_file.get(row["symbol"], "?")
        row["band"] = band_of(row["addr"])

    rows_by_file = Counter(r["file"] for r in rows)
    rows_by_band = Counter(r["band"] for r in rows)
    rows_by_symbol = defaultdict(list)
    for r in rows:
        rows_by_symbol[r["symbol"]].append(r["addr"])

    top_symbols = []
    for sym, addrs in rows_by_symbol.items():
        top_symbols.append({
            "symbol": sym,
            "rows": len(addrs),
            "file": symbol_file.get(sym, "?"),
            "span": span(addrs),
            "band": band_of(min(addrs)),
        })
    top_symbols.sort(key=lambda x: (-x["rows"], x["symbol"]))

    band_details = {}
    for band in sorted(rows_by_band):
        band_rows = [r for r in rows if r["band"] == band]
        band_syms = Counter(r["symbol"] for r in band_rows)
        band_files = Counter(r["file"] for r in band_rows)
        band_details[band] = {
            "rows": len(band_rows),
            "files": dict(band_files.most_common()),
            "top_symbols": [
                {"symbol": s, "rows": c, "file": symbol_file.get(s, "?")}
                for s, c in band_syms.most_common(12)
            ],
        }

    file_rows = []
    for f in files:
        prog = progress_by_stem.get(f["stem"], {"done": 0, "todo": 0})
        file_rows.append({
            "file": f["file"],
            "loc": f["loc"],
            "functions": len(f["functions"]),
            "done": prog.get("done", 0),
            "todo": prog.get("todo", 0),
            "clean_cps_rows": rows_by_file.get(f["file"], 0),
            "transliteration_file": bool(TRANSLITERATION_RE.search(f["file"])),
            "top_cps_symbols": [
                {"symbol": s, "rows": c}
                for s, c in Counter(
                    r["symbol"] for r in rows if r["file"] == f["file"]
                ).most_common(8)
            ],
        })
    file_rows.sort(key=lambda x: (-(x["clean_cps_rows"] + x["todo"]), x["file"]))

    data = {
        "generated_at": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "coverage": {
            "done": coverage["done"],
            "todo": coverage["todo"],
            "total": coverage["total"],
            "percent": coverage["percent"],
            "cps_rows_remaining": coverage["cps_rows_remaining"],
        },
        "inventory": {
            "game_files": len(files),
            "game_functions": sum(len(f["functions"]) for f in files),
            "renames_entries": len(renames),
            "fnmap_entries": count_fnmap_entries(),
            "clean_table_wrappers": count_clean_wrappers(),
            "generated_dispatch": generated_dispatch_stats(),
        },
        "remaining_cps_rows": {
            "total": len(rows),
            "by_band": {b: band_details[b]["rows"] for b in sorted(band_details)},
            "by_file": dict(rows_by_file.most_common()),
            "bands": band_details,
            "top_symbols": top_symbols[:120],
            "rows": rows,
        },
        "files": file_rows,
        "workstreams": [
            {"lane": "devin-ah", "worktree": "br2-wt-devin-ah", "scope": "0x8018xxxx script-VM/GPU emit band", "port": 19891},
            {"lane": "devin-ai", "worktree": "br2-wt-devin-ai", "scope": "0x8013xxxx CPS residual/ports", "port": 19892},
            {"lane": "devin-aj", "worktree": "br2-wt-devin-aj", "scope": "0x8019xxxx-0x801Axxxx CD/GPU/text band", "port": 19893},
            {"lane": "devin-ak", "worktree": "br2-wt-devin-ak", "scope": "0x8014xxxx-0x8017xxxx menu/battle/descriptor band", "port": 19894},
        ],
    }
    return data


def md_table(headers, rows):
    out = ["| " + " | ".join(headers) + " |", "|" + "---|" * len(headers)]
    for row in rows:
        out.append("| " + " | ".join(str(x).replace("|", "\\|") for x in row) + " |")
    return "\n".join(out)


def render(data):
    cov = data["coverage"]
    inv = data["inventory"]
    rem = data["remaining_cps_rows"]
    lines = []
    lines.append("# Full source / function tree map — br2-recomp")
    lines.append("")
    lines.append(f"Generated: {data['generated_at']} by `tools/tree_map.py`.")
    lines.append("")
    lines.append("This is the coverage map for the clean-room reconstruction. "
                 "`game/*.c` is the deliverable clean source; `generated/` is the "
                 "read-only recompiler oracle/fallback; `src/clean_table.c` is the "
                 "regenerated guest-address dispatch table.")
    lines.append("")
    lines.append("## Coverage snapshot")
    lines.append("")
    lines.append(md_table(
        ["Metric", "Value"],
        [
            ["Clean-port units done", cov["done"]],
            ["Clean-port units todo", cov["todo"]],
            ["Coverage", f"{cov['percent']}%"],
            ["Load-bearing clean_cps.map rows", cov["cps_rows_remaining"]],
            ["game/*.c files", inv["game_files"]],
            ["game/*.c functions", inv["game_functions"]],
            ["renames.map entries", inv["renames_entries"]],
            ["fnmap.c entries", inv["fnmap_entries"]],
            ["clean_table wrappers", inv["clean_table_wrappers"]],
            ["generated br2eu_func_* unique", inv["generated_dispatch"]["br2eu_func_unique"]],
            ["generated alias bodies unique", inv["generated_dispatch"]["alias_body_unique"]],
            ["generated dispatch case labels", inv["generated_dispatch"]["dispatch_case_labels"]],
        ],
    ))
    lines.append("")
    lines.append("## Source tree map")
    lines.append("")
    lines.append("| Path | Role |")
    lines.append("|---|---|")
    lines.append("| `game/*.c`, `game/*.h` | Clean C deliverable: gameplay, CD, save, menu, battle, gfx, VM, resolution, recon ports |")
    lines.append("| `game/renames.map` | Guest address → canonical clean name authority |")
    lines.append("| `game/fnmap.c` | Auto-generated guest address → host function map |")
    lines.append("| `game/clean_cps.map` | Guest continuation/piece addresses → CPS/CPS-continuation clean bodies |")
    lines.append("| `src/clean_table.c` | Auto-generated clean dispatch wrappers; regenerate only |")
    lines.append("| `generated/SLES_017.22_*` | Read-only MIPS→C oracle/fallback; never hand-edit |")
    lines.append("| `psxrecomp/` | Faithful PS1 runtime: CPU, memory, GPU, SPU, CD-ROM, DMA, IRQ, debug server |")
    lines.append("| `tools/` | Runtime probes, mode sweeps, progress/tree-map generators |")
    lines.append("| `proof/` | Audit/verification evidence per subsystem and session |")
    lines.append("")
    lines.append("## Remaining CPS frontier by guest band")
    lines.append("")
    band_rows = []
    for band, detail in rem["bands"].items():
        band_rows.append([
            band,
            detail["rows"],
            ", ".join(f"{k} ({v})" for k, v in list(detail["files"].items())[:5]),
            "; ".join(f"{s['symbol']} {s['rows']}" for s in detail["top_symbols"][:5]),
        ])
    lines.append(md_table(["Band", "Rows", "Top owner files", "Top clusters"], band_rows))
    lines.append("")
    lines.append("## game/*.c file map")
    lines.append("")
    file_rows = []
    for f in data["files"]:
        if not (f["done"] or f["todo"] or f["clean_cps_rows"] or f["functions"]):
            continue
        file_rows.append([
            f["file"],
            f["loc"],
            f["functions"],
            f["done"],
            f["todo"],
            f["clean_cps_rows"],
            "; ".join(f"{s['symbol']} {s['rows']}" for s in f["top_cps_symbols"][:4]),
        ])
    lines.append(md_table(
        ["File", "LOC", "Fns", "Done", "Todo", "CPS rows", "Top remaining clusters"],
        file_rows,
    ))
    lines.append("")
    lines.append("## Top remaining CPS clusters")
    lines.append("")
    top_rows = [
        [s["rows"], s["symbol"], s["file"], s["span"]]
        for s in rem["top_symbols"][:80]
    ]
    lines.append(md_table(["Rows", "Symbol", "File", "Addr span"], top_rows))
    lines.append("")
    lines.append("## Active parallel lanes")
    lines.append("")
    lane_rows = [[w["lane"], w["worktree"], w["scope"], w["port"]] for w in data["workstreams"]]
    lines.append(md_table(["Lane", "Worktree", "Scope", "Debug port"], lane_rows))
    lines.append("")
    lines.append("## Verification commands")
    lines.append("")
    lines.append("```bash")
    lines.append("cmake --build build -j8")
    lines.append('./build/BloodyRoar2_Recompiled --disc "disc/Bloody Roar 2 - Bringer of the New Age (Europe).cue" --debug-port 19890 --headless --game game_1pad.toml')
    lines.append("python3 tools/arcade_fight_mash.py 19890")
    lines.append("python3 tools/progress.py")
    lines.append("python3 tools/tree_map.py")
    lines.append("```")
    lines.append("")
    lines.append("## Completion criteria")
    lines.append("")
    lines.append("- All guest-reachable functions have clean C bodies or documented faithful CPS-continuation ports.")
    lines.append("- `generated/` is not load-bearing for game code at runtime.")
    lines.append("- macOS native build runs boot → attract → versus/arcade combat without wedges.")
    lines.append("- Every port is runtime-verified, not merely compile-clean.")
    lines.append("")
    return "\n".join(lines)


def main():
    data = build()
    DOCS.mkdir(parents=True, exist_ok=True)
    OUT_JSON.write_text(json.dumps(data, indent=2) + "\n")
    OUT_MD.write_text(render(data))
    cov = data["coverage"]
    print(f"tree map: {cov['percent']}% clean-port, {cov['cps_rows_remaining']} CPS rows left")
    print(f"wrote {OUT_JSON.relative_to(ROOT)}")
    print(f"wrote {OUT_MD.relative_to(ROOT)}")


if __name__ == "__main__":
    sys.exit(main())
