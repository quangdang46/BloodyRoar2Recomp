#!/usr/bin/env python3
"""gen_cps_clean.py — mechanically transliterate a generated CPS function
(generated/SLES_017.22_full_*.c `br2eu_func_*`/`br2eu_psx_alias_body_*`) into a
clean game/*.c coroutine body.

The generated CPS code is ALREADY the right shape: a cpu->pc continuation
switch, block_* labels + goto, psx_check_interrupts_at yield checks, and
cpu->pc=<callee>; return tail-dispatches. The "clean port" is a
source-to-source transform that:

  * keeps  cpu->gpr[]/cpu->pc/psx_check_interrupts_at/goto/case structure,
  * drops all cycle/icache/cosim/debug/PGXP instrumentation and #ifdef guards,
  * unwraps the { uint32_t _pgx* = ...; REAL_OP; PGXP_*(...); } temporaries,
  * rewrites psx_cyc_load_*/cpu->write_* to br2_ld*/br2_st*,
  * emits `void <name>(void)` with `CPUState *cpu = clean_cpu_state();`.

Usage: python3 game/gen_cps_clean.py 0x80197B30 [more addrs...]
Prints the transformed C for each addr to stdout (for inspection / paste).
"""
import re, sys, glob, os, bisect

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GEN = os.path.join(ROOT, 'generated')

# instrumentation / non-semantic substrings (a line containing one of these is
# dropped UNLESS it also carries a real cpu-> op we must keep)
DROP_SUBSTR = [
    'psx_cyc_step', 'psx_icache_fetch', 'cosim_', 'debug_server',
    'PGXP_', 'psx_slice_block', 'psx_cyc_bb', 'psx_store_cycle_barrier',
    'g_debug_last_store_pc', 'psx_vsync_query', 'debug_server_log_call_entry',
    # stale-static guard: clean cps_ siblings are always "native", so the
    # guarded direct-call (next line) is always the correct path.
    'psx_game_text_native_ok',
]
DROP_LINE_RE = [
    re.compile(r'^\s*#'),                 # all preprocessor directives
    re.compile(r'_psx_cyc_bb_guard'),
    re.compile(r'label compatibility'),
]

# a "real op" inside a _pgx brace: gpr assign, or a mem read/write call
REAL_OP_RE = re.compile(
    r'(cpu->gpr\[\d+\]\s*=[^;]*;'
    r'|cpu->(?:write|read)_(?:word|half|byte)\s*\([^;]*\);'
    r'|cpu->gpr\[\d+\]\s*=\s*psx_cyc_load_\w+\s*\([^;]*\);)')

# --timing mode: CD/IRQ-region faithful CPS. Keeps the per-instruction
# psx_cyc_step / psx_cyc_load_* / psx_cyc_lwc2_read / psx_icache_fetch /
# psx_slice_block calls that the default transform strips — without them a
# cps_ piece runs its whole block on a frozen cycle counter and device
# deadlines (CD IRQ, DMA, VBlank) never service inside the piece (the
# cps_fallthrough_cycle_wedge.md intra-piece timing loss). Still drops
# debug/cosim/PGXP instrumentation and the cycle-batch defer calls (charges
# then take the unbatched psx_cyc_charge -> psx_advance_cycles path, which is
# the same accounting generated code performs at every flush boundary).
TIMING = False
DROP_SUBSTR_TIMING = [d for d in DROP_SUBSTR
                      if d not in ('psx_cyc_step', 'psx_icache_fetch',
                                   'psx_slice_block')]

_LOAD_RE = re.compile(
    r'psx_cyc_load_(word|half|byte)\s*\(\s*cpu\s*,\s*(.+?)\s*,\s*\d+\s*,\s*0x[0-9a-fA-F]+u?\s*\)')
# cpu->read_word/read_half/read_byte are function pointers bound to the
# MMIO-aware psx_* accessors — correct for BOTH main RAM and 0x1F801xxx
# hardware regs. This is the faithful choice: br2_ld32 would read the wrong
# memory for MMIO (guest_at aliases 0x1F801xxx into low RAM).
_LOAD_RD = {'word': 'cpu->read_word', 'byte': 'cpu->read_byte', 'half': 'cpu->read_half'}

# MIPS unaligned word ops. psx_lwl/lwr(cpu, addr, rtval, rt, mask) merge an
# aligned word into rt; psx_swl/swr(cpu, addr, rtval) store part of rtval.
# br2_* equivalents use the MMIO-aware cpu->read/write accessors (no per-access
# cycle charge — clean_cost is the sole timing model).
_UNAL_RE = re.compile(
    r'psx_(lwl|lwr|swl|swr)\s*\(\s*cpu\s*,\s*(.+?)\s*,\s*(.+?)\s*'
    r'(?:\s*,\s*\d+\s*,\s*0x[0-9a-fA-F]+u?\s*)?\s*\)')
# split-piece fallthrough: br2eu_func_<entry>(cpu) / br2eu_psx_alias_body_<e>(cpu)
# is a synchronous call to the next CPS split piece of the same logical fn.
_FT_RE = re.compile(
    r'\b(?:br2eu_func_|br2eu_psx_alias_body_)([0-9a-fA-F]{8})\s*\(\s*cpu\s*\)')
# --timing mode: psx_lwl/lwr/swl/swr are static inline in the generated
# SLES decls header (invisible to game/*.c). Route them to file-local
# cpst_* helpers that keep the generated cycle semantics verbatim
# (psx_cyc_load_word interlock for loads, psx_store_cycle_barrier for
# stores). Arg list is captured whole — args are simple exprs, at most
# one paren nesting level.
_UNAL_T_RE = re.compile(
    r'\bpsx_(lwl|lwr|swl|swr)\s*\(\s*((?:[^()]|\([^()]*\))*)\)')
# 2-arg alias dispatch: br2eu_psx_alias_body_<base>(cpu, 0x<entry>u) tail-enters
# the shared host body at guest entry <entry> — equivalent to dispatching
# cpu->pc = <entry> through clean_try_dispatch.
_ALIAS_CALL_RE = re.compile(
    r'\bbr2eu_psx_alias_body_[0-9a-fA-F]{8}\s*\(\s*cpu\s*,\s*'
    r'0x([0-9a-fA-F]+)u?\s*\)\s*;?')


# COP2 lwc2: psx_cyc_lwc2_read(cpu, addr) is a 32-bit GTE load == cpu->read_word
# (the cycle accounting is instrumentation; clean_cost is the timing model).
_LWC2_RE = re.compile(r'psx_cyc_lwc2_read\s*\(\s*cpu\s*,\s*(.+?)\s*\)')
# temp decl inside a _pgx brace group:  uint32_t _pgxa = EXPR;  /  _pgxv = ...
_PGX_DECL_RE = re.compile(r'uint32_t\s+(_pgx\w+)\s*=\s*([^;]+);')
# per-instruction anchor emitted on PGXP probe lines: /* 0xADDR: 0xENC */
_ANCHOR_RE = re.compile(r'/\* 0x[0-9A-Fa-f]+: 0x[0-9A-Fa-f]+\s*\*/')


def _sub_temps(expr, tmap):
    """Replace _pgx* identifiers in expr with their (already-resolved) values."""
    for name in sorted(tmap, key=len, reverse=True):
        expr = re.sub(r'\b' + re.escape(name) + r'\b', '(' + tmap[name] + ')', expr)
    return expr


def _conv(expr):
    """Apply load/store semantic rewrites to an expression/statement."""
    if not TIMING:
        expr = _LWC2_RE.sub(lambda m: f'cpu->read_word({m.group(1).strip()})', expr)
        expr = _sub_loads(expr)
    return expr


def unwrap_pgx_group(text):
    """Unwrap a `{ ... _pgx ... PGXP_* ... }` instrumentation group.

    The generated code declares block-scoped `uint32_t _pgxa/_pgxv = EXPR;`
    temps, runs the real op using them, then a PGXP_* probe. We record each
    temp's resolved expr (substituting earlier temps + lwc2->read_word), drop
    the decls/probes/barriers, and emit the surviving real op(s) with temps
    substituted. Handles COP2 lwc2/swc2 (cpu->gte_data / gte_write_data /
    gte_precision_store_word) which REAL_OP_RE alone would drop or leave
    undeclared."""
    tmap = {}
    # resolve temp decls in order (exprs may reference earlier temps)
    for m in _PGX_DECL_RE.finditer(text):
        name, expr = m.group(1), m.group(2).strip()
        expr = _sub_temps(expr, tmap)
        tmap[name] = _conv(expr).strip()
    # salvage per-instruction anchors off the PGXP probe lines before
    # stripping them (probe i annotates real op i, in order)
    anchors = _ANCHOR_RE.findall(text)
    text = _ANCHOR_RE.sub('', text)
    # strip temp decls, PGXP_* probes, debug/barrier lines
    body = _PGX_DECL_RE.sub('', text)
    body = re.sub(r'PGXP_\w+\s*\([^;]*\)\s*;?', '', body)
    body = re.sub(r'g_debug_last_store_pc\s*=\s*[^;]+;', '', body)
    body = re.sub(r'psx_store_cycle_barrier\s*\(\s*\)\s*;?', '', body)
    if not TIMING:
        body = re.sub(r'psx_cyc_step\s*\([^;]*\)\s*;?', '', body)
    # drop stray braces / whitespace
    body = body.replace('{', ' ').replace('}', ' ')
    # keep only real statements: gpr/gte_data assign, cpu->read/write_*,
    # gte_write_data / gte_precision_store_word / gte_read_data calls, cps_ fallthrough
    keep_re = (r'^(cpu->gpr\[|cpu->gte_data\[|cpu->(?:read|write)_(?:word|half|byte)\s*\(|'
               r'gte_write_data\s*\(|gte_precision_store_word\s*\(|gte_read_data\s*\(|'
               r'cps_[0-9a-f]|br2_lw|br2_sw|psx_(?:lwl|lwr|swl|swr)\s*\()')
    if TIMING:
        keep_re = keep_re[:-1] + r'|psx_|_jt_)'
    stmts = []
    for st in body.split(';'):
        st = st.strip()
        if not st:
            continue
        if re.match(keep_re, st):
            stmts.append(_sub_loads(_sub_temps(st, tmap)).strip() + ';')
    # re-attach salvaged anchors: probe i documents op i; extras go on the last
    for k, a in enumerate(anchors):
        if k < len(stmts):
            stmts[k] = stmts[k].rstrip() + '  ' + a
        elif stmts:
            stmts[-1] = stmts[-1].rstrip() + '  ' + a
    return stmts


def _sub_loads(s):
    """Rewrite generated load ops to br2_*/cpst_* accessor calls."""
    if not TIMING:
        s = _LOAD_RE.sub(lambda m: f'{_LOAD_RD[m.group(1)]}({m.group(2).strip()})', s)
        s = _LWC2_RE.sub(lambda m: f'cpu->read_word({m.group(1).strip()})', s)
        s = _UNAL_RE.sub(lambda m: f'br2_{m.group(1)}(cpu, {m.group(2).strip()}, {m.group(3).strip()})', s)
    else:
        s = _UNAL_T_RE.sub(lambda m: f'cpst_{m.group(1)}({m.group(2).strip()})', s)
    s = _FT_RE.sub(lambda m: f'cps_{m.group(1).lower()}()', s)
    s = _ALIAS_CALL_RE.sub(lambda m: f'cpu->pc = 0x{m.group(1)}u; return;', s)
    return s


def rewrite_op(op):
    """Rewrite one real-op statement (no leading brace)."""
    op = op.strip()
    op = _sub_loads(op)
    # cpu->write_*/cpu->read_* are already MMIO-safe — keep verbatim.
    return op


def rewrite_line(ln):
    """Rewrite a non-brace semantic line; return None to drop it."""
    if not ln.strip():
        return ln
    drops = DROP_SUBSTR_TIMING if TIMING else DROP_SUBSTR
    for d in drops:
        if d in ln and 'psx_check_interrupts_at' not in ln:
            return None
    if any(r.search(ln) for r in DROP_LINE_RE):
        return None
    return _sub_loads(ln)


def find_body(addr):
    """Locate the generated function whose block-range contains `addr`.
    Returns (func_name, body_text, path). Continuations share the parent body."""
    best = None
    for path in glob.glob(os.path.join(GEN, 'SLES_017.22_full_*.c')):
        txt = open(path, errors='replace').read()
        for m in re.finditer(
                r'void (br2eu_func_[0-9a-fA-F]+|br2eu_psx_alias_body_[0-9a-fA-F]+)'
                r'\(CPUState\*\s*cpu\s*(?:,\s*uint32_t\s+\w+\s*)?\)\s*\{', txt):
            name = m.group(1)
            start = m.end()
            end = txt.find('\n}\n', start)
            if end < 0:
                continue
            body = txt[start:end]
            # Match quality: a body that names `addr` as a case label or
            # block label is a true entry/block match; a body that only has
            # the /* 0xADDR: ENC */ instruction anchor contains it mid-block.
            # Prefer true matches — e.g. alias bodies list every alias entry
            # in switch(entry), while the plain parent func merges the same
            # guest addr into a larger block.
            quality = 0
            if (f'case 0x{addr:08X}u' in body or f'case 0x{addr:x}u' in body or
                    f'block_{addr:08X}:' in body or f'block_{addr:08x}:' in body):
                quality = 2
            elif f'/* 0x{addr:08X}:' in body:
                quality = 1
            covers = quality > 0
            if covers and 'block_' in body:
                # Exact-entry match wins over a larger parent that merely
                # contains the addr as an instruction anchor: when the
                # recompiler emitted a standalone piece at this addr
                # (br2eu_func_<addr>), guest dispatch enters THAT piece,
                # not the parent's mid-block instruction.
                if name.lower().endswith(f'_{addr:08x}'):
                    return (name, body, path)
                if best is None or quality > best[3] or \
                        (quality == best[3] and len(body) > len(best[1])):
                    best = (name, body, path, quality)
    return best[:3] if best else None


def _truncate_embedded_entry(body, entry):
    """Emit a body variant whose FIRST block starts executing at guest
    instruction `entry` (a mid-block jal target). Only the first block can
    host an embedded entry: it is reachable solely via function dispatch,
    so dropping its leading instructions is safe — no internal goto targets
    the block head. Later blocks are branch targets and must stay whole.

    Returns the rewritten body, or None if `entry` is not an instruction
    anchor inside the first block (caller must not emit a body then — a
    plain parent transliteration would execute instructions the guest
    entry point skips)."""
    m = re.search(r'(?m)^block_[0-9A-Fa-f]+:', body)
    if not m:
        return None
    lines = body.split('\n')
    # first-block line range: [bi, b_end)
    bi = next(i for i, l in enumerate(lines) if re.match(r'^block_[0-9A-Fa-f]+:', l))
    b_end = next((i for i in range(bi + 1, len(lines))
                  if re.match(r'^block_[0-9A-Fa-f]+:', lines[i])), len(lines))
    block_label = re.match(r'block_([0-9A-Fa-f]+):', lines[bi]).group(1)
    block_addr = int(block_label, 16)
    # find the op line anchored at entry inside the first block
    pat = f'/* 0x{entry:08X}:'
    op_i = None
    for i in range(bi, b_end):
        if pat in lines[i]:
            op_i = i
            break
    if op_i is None or op_i == bi:
        return None
    # entry instr's prelude starts after the previous instr's cosim_instr
    # #endif. Walk back from the op line to the previous cosim_instr.
    cut = None
    for i in range(op_i - 1, bi - 1, -1):
        if 'cosim_instr(' in lines[i]:
            for j in range(i + 1, min(i + 6, len(lines))):
                if lines[j].strip() == '#endif':
                    cut = j + 1
                    break
            break
    if cut is None:
        return None
    # prologue = block head through the first timing fetch/step line
    # (kept so the icache fetch + slice guard still bracket the block).
    p_end = None
    for i in range(bi, cut):
        if 'psx_icache_fetch(' in lines[i] or 'psx_cyc_step(' in lines[i]:
            p_end = i + 1
            break
    if p_end is None:
        return None
    # rewrite the slice guard inside the prologue only: entry addr +
    # reduced instr budget (bcyc counts 4-byte instr slots block-start..end).
    skipped = (entry - block_addr) // 4
    prologue = []
    for l in lines[bi:p_end]:
        if 'psx_slice_block(' in l:
            l = re.sub(
                r'psx_slice_block\(cpu, 0x[0-9A-Fa-f]+u, (\d+)u,',
                lambda mm: (f'psx_slice_block(cpu, 0x{entry:08X}u, '
                            f'{max(1, int(mm.group(1)) - skipped)}u,'),
                l, count=1)
        prologue.append(l)
    kept = lines[:bi] + prologue + lines[cut:]
    body2 = '\n'.join(kept)
    # rename the truncated block label so it reads as the embedded entry
    body2 = body2.replace(f'block_{block_label}:', f'block_{entry:08X}:', 1)
    # explicit _cont case for the embedded entry (default fallthrough would
    # also reach it, but the case documents the dispatch contract).
    body2 = re.sub(r'(switch \(_cont\) \{\n)',
                   rf'\1            case 0x{entry:08X}u: goto block_{entry:08X};\n',
                   body2, count=1)
    return body2


def transform(body):
    """Transform one generated function body into clean CPS C."""
    out = []
    lines = body.split('\n')
    i, n = 0, len(lines)
    while i < n:
        ln = lines[i]
        s = ln.strip()
        # _pgx / PGXP wrapped op (spans up to ~5 lines until '}')
        if '{' in ln and ('_pgx' in ln or 'PGXP' in ln or 'g_debug' in ln
                          or 'psx_store_cycle_barrier' in ln):
            grp = [ln]
            j = i
            while '}' not in grp[-1] and j + 1 < n and j - i < 6:
                j += 1
                grp.append(lines[j])
            for st in unwrap_pgx_group('\n'.join(grp)):
                out.append('    ' + st)
            i = j + 1
            continue
        # bare PGXP continuation line (safety). The probe's trailing
        # '/* 0xADDR: 0xENC */' anchor documents the guest instruction the
        # preceding real op implements — salvage it onto that op so regen
        # keeps the per-instruction traceability anchors.
        if 'PGXP_' in ln:
            m = _ANCHOR_RE.search(ln)
            if m and out and out[-1].strip():
                out[-1] = out[-1].rstrip() + '  ' + m.group(0)
            i += 1
            continue
        op = rewrite_line(ln)
        if op is not None:
            out.append(op)
        i += 1
    body = '\n'.join(out)
    # Route every split-piece / next-function fallthrough through dispatch.
    # _FT_RE emits a bare cps_X() call, which runs the whole piece chain in ONE
    # clean_try_dispatch — cost is charged once for the entry piece and cpu->pc
    # is never updated between pieces, so the per-piece cycle accounting and
    # CPS resume contract collapse and IRQ/device deadlines starve (the early
    # boot wedge). Emitting `cpu->pc = piece; return` makes each boundary a
    # real dispatch — the same tail-dispatch the generated body uses.
    body = re.sub(r'cps_([0-9a-fA-F]{8})\(\)\s*;\s*(?:return\s*;)?',
                  lambda m: f'cpu->pc = 0x{m.group(1)}u; return;', body)
    # The generated tail emits BOTH a 'fallthrough to split piece' dispatch
    # and a 'fallthrough to next function' dispatch to the same target —
    # after the stale-static guards are dropped they become two consecutive
    # identical `cpu->pc = X; return;` lines and the second is unreachable.
    # Collapse them, keeping the first (split-piece boundary) comment.
    dedup = []
    prev_pc = None
    for ln in body.split('\n'):
        code = ln.split('/*')[0].strip()
        m = re.fullmatch(r'cpu->pc = (0x[0-9a-fA-F]+u); return;', code)
        if m and m.group(1) == prev_pc:
            continue
        prev_pc = m.group(1) if m else None
        dedup.append(ln)
    return '\n'.join(dedup)


FILE_HDR = '''/* cps_clean.c — AUTO-GENERATED clean CPS transliterations.
 * Regenerate:  python3 game/gen_cps_clean.py --file 0xADDR [0xADDR...]
 * Do NOT hand-edit — fix game/gen_cps_clean.py and regenerate.
 *
 * Each cps_<addr> is a faithful CPS transliteration of the generated
 * br2eu_func_* body: identical guest ops/order/yield points, minus cycle/
 * icache/cosim/debug instrumentation. Memory ops use the cpu->read_word /
 * cpu->write_word accessor family (MMIO-aware) so both main RAM and
 * 0x1F801xxx hardware regs resolve correctly. Dispatch addrs are registered
 * in game/clean_cps.map.
 */
#include <stdint.h>
#include "cpu_state.h"

extern CPUState *clean_cpu_state(void);
extern void psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);
extern int  psx_ws_cull_sltiu(uint32_t sx, uint32_t imm);\nextern void psx_restore_state_escape(void);

/* MIPS unaligned word accessors — faithful to psx_lwl/lwr/swl/swr but on the
 * MMIO-aware cpu read/write accessor path (no per-access cycle charge). */
static inline uint32_t br2_lwl(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    uint32_t word = cpu->read_word(addr & ~3u);
    switch (addr & 3u) {
        case 0: return (rt_value & 0x00FFFFFFu) | (word << 24);
        case 1: return (rt_value & 0x0000FFFFu) | (word << 16);
        case 2: return (rt_value & 0x000000FFu) | (word << 8);
        default: return word;
    }
}
static inline uint32_t br2_lwr(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    uint32_t word = cpu->read_word(addr & ~3u);
    switch (addr & 3u) {
        case 0: return word;
        case 1: return (rt_value & 0xFF000000u) | (word >> 8);
        case 2: return (rt_value & 0xFFFF0000u) | (word >> 16);
        default: return (rt_value & 0xFFFFFF00u) | (word >> 24);
    }
}
static inline void br2_swl(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    uint32_t aligned = addr & ~3u;
    uint32_t word = cpu->read_word(aligned);
    switch (addr & 3u) {
        case 0: word = (word & 0xFFFFFF00u) | (rt_value >> 24); break;
        case 1: word = (word & 0xFFFF0000u) | (rt_value >> 16); break;
        case 2: word = (word & 0xFF000000u) | (rt_value >> 8); break;
        default: word = rt_value; break;
    }
    cpu->write_word(aligned, word);
}
static inline void br2_swr(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    uint32_t aligned = addr & ~3u;
    uint32_t word = cpu->read_word(aligned);
    switch (addr & 3u) {
        case 0: word = rt_value; break;
        case 1: word = (word & 0x000000FFu) | (rt_value << 8); break;
        case 2: word = (word & 0x0000FFFFu) | (rt_value << 16); break;
        default: word = (word & 0x00FFFFFFu) | (rt_value << 24); break;
    }
    cpu->write_word(aligned, word);
}

/* --timing unaligned word ops: verbatim ports of the generated
 * SLES_017.22_decls.h psx_lwl/lwr/swl/swr (static inline there, so
 * invisible to game/*.c). Loads keep the full psx_cyc_load_word
 * interlock; stores keep psx_store_cycle_barrier + read-modify-write. */
static inline uint32_t cpst_lwl(CPUState *cpu, uint32_t addr, uint32_t rt_value, uint32_t rt, uint32_t reg_mask) {
    uint32_t word = psx_cyc_load_word(cpu, addr & ~3u, rt, reg_mask);
    switch (addr & 3u) {
        case 0: return (rt_value & 0x00FFFFFFu) | (word << 24);
        case 1: return (rt_value & 0x0000FFFFu) | (word << 16);
        case 2: return (rt_value & 0x000000FFu) | (word << 8);
        default: return word;
    }
}
static inline uint32_t cpst_lwr(CPUState *cpu, uint32_t addr, uint32_t rt_value, uint32_t rt, uint32_t reg_mask) {
    uint32_t word = psx_cyc_load_word(cpu, addr & ~3u, rt, reg_mask);
    switch (addr & 3u) {
        case 0: return word;
        case 1: return (rt_value & 0xFF000000u) | (word >> 8);
        case 2: return (rt_value & 0xFFFF0000u) | (word >> 16);
        default: return (rt_value & 0xFFFFFF00u) | (word >> 24);
    }
}
static inline void cpst_swl(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    psx_store_cycle_barrier();
    uint32_t aligned = addr & ~3u;
    uint32_t word = cpu->read_word(aligned);
    switch (addr & 3u) {
        case 0: word = (word & 0xFFFFFF00u) | (rt_value >> 24); break;
        case 1: word = (word & 0xFFFF0000u) | (rt_value >> 16); break;
        case 2: word = (word & 0xFF000000u) | (rt_value >> 8); break;
        default: word = rt_value; break;
    }
    cpu->write_word(aligned, word);
}
static inline void cpst_swr(CPUState *cpu, uint32_t addr, uint32_t rt_value) {
    psx_store_cycle_barrier();
    uint32_t aligned = addr & ~3u;
    uint32_t word = cpu->read_word(aligned);
    switch (addr & 3u) {
        case 0: word = rt_value; break;
        case 1: word = (word & 0x000000FFu) | (rt_value << 8); break;
        case 2: word = (word & 0x0000FFFFu) | (rt_value << 16); break;
        default: word = (word & 0x00FFFFFFu) | (rt_value << 24); break;
    }
    cpu->write_word(aligned, word);
}

/* MIPS GPR names — file-local aliases for cpu->gpr[N] (readability). */
#define zero cpu->gpr[0]
#define at   cpu->gpr[1]
#define v0   cpu->gpr[2]
#define v1   cpu->gpr[3]
#define a0   cpu->gpr[4]
#define a1   cpu->gpr[5]
#define a2   cpu->gpr[6]
#define a3   cpu->gpr[7]
#define t0   cpu->gpr[8]
#define t1   cpu->gpr[9]
#define t2   cpu->gpr[10]
#define t3   cpu->gpr[11]
#define t4   cpu->gpr[12]
#define t5   cpu->gpr[13]
#define t6   cpu->gpr[14]
#define t7   cpu->gpr[15]
#define s0   cpu->gpr[16]
#define s1   cpu->gpr[17]
#define s2   cpu->gpr[18]
#define s3   cpu->gpr[19]
#define s4   cpu->gpr[20]
#define s5   cpu->gpr[21]
#define s6   cpu->gpr[22]
#define s7   cpu->gpr[23]
#define t8   cpu->gpr[24]
#define t9   cpu->gpr[25]
#define k0   cpu->gpr[26]
#define k1   cpu->gpr[27]
#define gp   cpu->gpr[28]
#define sp   cpu->gpr[29]
#define fp   cpu->gpr[30]
#define ra   cpu->gpr[31]
'''

_TIMING_DOC = '''/* cd_irq_probe.c — timing-faithful clean CPS transliterations for the
 * CD/IRQ region (guest 0x8018xxxx-0x801Bxxxx).
 *
 * Generated by game/gen_cps_clean.py --timing. Unlike the game-logic cps_
 * bodies in cps_clean.c, these KEEP the per-instruction psx_cyc_step /
 * psx_cyc_load_* / psx_icache_fetch / psx_slice_block calls, so device
 * deadlines (CD IRQ, DMA, VBlank) service inside a piece exactly as in the
 * generated twin — the intra-piece timing loss that wedged the CD/IRQ region
 * (proof/cps_fallthrough_cycle_wedge.md) does not apply here.
 * Do NOT hand-edit bodies; fix gen_cps_clean.py and regenerate.
 * Dispatch addrs are registered in game/clean_cps.map.
 */'''


def file_hdr():
    """Mode-aware emitted header: right doc text + only the helper set the
    mode uses (br2_* for cps_clean.c, cpst_* for cd_irq_probe.c)."""
    hdr = FILE_HDR
    if TIMING:
        hdr = re.sub(r'/\* cps_clean\.c — AUTO-GENERATED.*?\*/',
                     _TIMING_DOC, hdr, count=1, flags=re.S)
        hdr = re.sub(r'/\* MIPS unaligned word accessors.*?(?=/\* --timing unaligned)',
                     '', hdr, flags=re.S)
    else:
        hdr = re.sub(r'/\* --timing unaligned word ops.*?(?=/\* MIPS GPR names)',
                     '', hdr, flags=re.S)
    return hdr



GPR_NAMES = ['zero','at','v0','v1','a0','a1','a2','a3','t0','t1','t2','t3','t4',
             't5','t6','t7','s0','s1','s2','s3','s4','s5','s6','s7','t8','t9',
             'k0','k1','gp','sp','fp','ra']
_GPR_RE = re.compile(r'cpu->gpr\[(\d+)\]')

def rename_temps(body):
    """Rename generated _bc_<addr>/_jt_<addr> temps to the committed
    addr-keyed convention cond_<ADDR> / jt_<ADDR> (the scripted band passes
    normalized every body to this form; regen must match it)."""
    body = re.sub(r'\b_bc_([0-9a-fA-F]+)\b', r'cond_\1', body)
    return re.sub(r'\b_jt_([0-9a-fA-F]+)\b', r'jt_\1', body)


_FOLD_RE = re.compile(
    r'\b([A-Za-z_]\w*) = \1 (<<|>>|\+|-|&|\||\^) ([^;=][^;]*);')

def fold_idioms(body):
    """`x = x OP e;` -> `x OP= e;` (+1/-1 -> ++/--). Readability pass matching
    the hand-applied convention in cps_clean.c/cd_irq_probe.c; applied to
    code outside /* */ comments only."""
    def rep(m):
        var, op, expr = m.group(1), m.group(2), m.group(3).strip()
        if op == '+':
            mm = re.match(r'^-\s*(\d+)$', expr)
            if mm:
                n = int(mm.group(1))
                return f'{var}--;' if n == 1 else f'{var} -= {n};'
            if expr == '1':
                return f'{var}++;'
            return f'{var} += {expr};'
        if op == '-':
            mm = re.match(r'^-\s*(\d+)$', expr)
            if mm:
                n = int(mm.group(1))
                return f'{var}++;' if n == 1 else f'{var} += {n};'
            if expr == '1':
                return f'{var}--;'
            return f'{var} -= {expr};'
        return f'{var} {op}= {expr};'
    out = []
    inblock = False
    for ln in body.split('\n'):
        res = ''
        i = 0
        while i < len(ln):
            if inblock:
                e = ln.find('*/', i)
                if e < 0:
                    res += ln[i:]
                    i = len(ln)
                    break
                res += ln[i:e + 2]
                inblock = False
                i = e + 2
                continue
            st = ln.find('/*', i)
            if st < 0:
                res += _FOLD_RE.sub(rep, ln[i:])
                i = len(ln)
                break
            res += _FOLD_RE.sub(rep, ln[i:st])
            e = ln.find('*/', st)
            if e < 0:
                res += ln[st:]
                inblock = True
                i = len(ln)
                break
            res += ln[st:e + 2]
            i = e + 2
        out.append(res)
    return '\n'.join(out)


# f15413fe readability folds, ported into the transformer so regen keeps them:
#  1. drop a `cpu->pc = X; return;` line when the previous emitted line is
#     also a dispatch-return (unreachable duplicate — the first already
#     returned; ~231 sites in cps_clean.c)
#  2. `X = 0xHHHH << 16;` + `X +/-= off;` -> `X = 0xVVVVVVVVu; /* base off */`
#  3. `X <<= 16;`/`X = X << 16;` + `X = (int32_t)X >> 16;` ->
#     `X = (int32_t)(int16_t)X;`  (adjacent pairs only — delay-slot-separated
#     pairs keep the two-step form, matching the committed convention)
_DISPATCH_RET_RE = re.compile(r'^\s*cpu->pc = 0x[0-9a-fA-F]+u;\s*return;')
_LUI_RE = re.compile(
    r'^(\s*)([A-Za-z_]\w*) = 0x([0-9a-fA-F]+) << 16;\s*(/\*[^*]*\*/)?\s*$')
_OFF_RE = re.compile(
    r'^(\s*)([A-Za-z_]\w*) ([+\-])= (-?(?:0x[0-9a-fA-F]+|\d+));\s*$')
_SHL_RE = re.compile(
    r'^(\s*)([A-Za-z_]\w*) (?:<<= 16|= \2\s*<< 16);\s*$')
_SRA_RE = re.compile(
    r'^\s*([A-Za-z_]\w*) = \(int32_t\)\1 >> 16;\s*$')


def _off_val(s):
    return int(s, 16) if s.lower().startswith('0x') else int(s)


# Instruction anchors (/* 0xADDR: 0xENC */) salvaged onto op lines are
# trailing comment groups — the fold patterns below must match the code
# stem only and re-attach every comment or the anchors would silently
# disable the folds (and dropping them would lose traceability).
_TRAIL_RE = re.compile(r'((?:\s*/\*.*?\*/)+)\s*$')


def _split_trail(ln):
    """Split trailing /* */ comment groups off a code line -> (code, trail)."""
    m = _TRAIL_RE.search(ln)
    if m:
        return ln[:m.start()].rstrip(), m.group(1).strip()
    return ln.rstrip(), ''


def fold_cps_readability(body):
    lines = body.split('\n')
    out = []
    prev_sig = ''
    i = 0
    while i < len(lines):
        ln = lines[i]
        if (_DISPATCH_RET_RE.match(ln) and _DISPATCH_RET_RE.match(prev_sig)):
            i += 1
            continue
        code, trail = _split_trail(ln)
        m1 = _LUI_RE.match(code)
        if m1:
            var, ind = m1.group(2), m1.group(1)
            base = int(m1.group(3), 16) << 16
            if i + 1 < len(lines):
                code2, trail2 = _split_trail(lines[i + 1])
                m2 = _OFF_RE.match(code2)
                if m2 and m2.group(2) == var:
                    off = _off_val(m2.group(4))
                    if m2.group(3) == '-':
                        off = -off
                    val = (base + off) & 0xFFFFFFFF
                    cmts = f'  /* 0x{base:08X} {off} */'
                    if trail:
                        cmts += '  ' + trail
                    if trail2:
                        cmts += '  ' + trail2
                    out.append(f'{ind}{var} = 0x{val:08X}u;{cmts}')
                    prev_sig = out[-1]
                    i += 2
                    continue
            # bare LUI const build: X = 0xHHHH << 16 -> X = 0xHHHH0000u
            cmt = trail or f'/* 0x{base:08X} */'
            out.append(f'{ind}{var} = 0x{base:08X}u;  {cmt}')
            prev_sig = out[-1]
            i += 1
            continue
        m1 = _SHL_RE.match(code)
        if m1 and i + 1 < len(lines):
            code2, trail2 = _split_trail(lines[i + 1])
            m2 = _SRA_RE.match(code2)
            if m2 and m2.group(1) == m1.group(2):
                var, ind = m1.group(2), m1.group(1)
                cmts = ''
                if trail:
                    cmts += '  ' + trail
                if trail2:
                    cmts += '  ' + trail2
                out.append(f'{ind}{var} = (int32_t)(int16_t){var};{cmts}')
                prev_sig = out[-1]
                i += 2
                continue
        out.append(ln)
        if ln.strip():
            prev_sig = ln
        i += 1
    return '\n'.join(out)


_SETCC_RE = re.compile(
    r'^(\s*)([A-Za-z_]\w*) = (\(.*\)) \? 1 : 0;\s*(/\*.*\*/)?\s*$')


def _is_pure_cmp(e):
    """True if expr e (inside the outer parens of a `(...) ? 1 : 0`)
    is a comparison/logical expression whose value is already 0/1, so
    dropping the ternary is semantics-preserving. Conservative: any
    depth-0 arithmetic/bitwise/comma/ternary operator rejects."""
    depth = 0
    has_cmp = False
    prev = ''
    i = 0
    while i < len(e):
        c = e[i]
        if c == '(':
            depth += 1
        elif c == ')':
            depth -= 1
        elif depth == 0:
            two = e[i:i + 2]
            if two in ('<=', '>=', '==', '!='):
                has_cmp = True
                i += 2
                prev = ')'
                continue
            if c in '<>':
                has_cmp = True
            elif c in '+-':
                if prev not in '(<>=!&|+-*/%^,?:' and prev != '':
                    return False          # binary arith at top level
            elif c in '*/%&|^?,':
                return False
        if not c.isspace():
            prev = c
        i += 1
    return has_cmp


def fold_setcc(body):
    """`X = (<cmp>) ? 1 : 0;` -> `X = <cmp>;` — setcc-style ternaries the
    generated code emits for slt/sltiu/sgt; the comparison already yields
    0/1 so the ternary is noise (~1240 sites across the clean files)."""
    out = []
    for ln in body.split('\n'):
        m = _SETCC_RE.match(ln)
        if m and _is_pure_cmp(m.group(3)[1:-1]):
            cmt = f'  {m.group(4)}' if m.group(4) else ''
            out.append(f'{m.group(1)}{m.group(2)} = {m.group(3)[1:-1]};{cmt}')
        else:
            out.append(ln)
    return '\n'.join(out)


_LBL_ONLY_RE = re.compile(
    r'^[}\s]*\}?\s*else\s*\{?\s*$|^[{};\s]*$')


def fold_fallthrough_gotos(body):
    """Delete `goto block_X;` when block_X is the NEXT block_ label in layout
    order and only braces/else/comments intervene — CPS emitters place the
    not-taken/dispatch target immediately after the branch, so the goto is a
    no-op fallthrough (~1500 sites across cps_clean.c). Conservative: any
    executable line between the goto and the next label keeps the goto."""
    ls = body.split('\n')
    labpos = [(i, re.match(r'\s*block_([0-9A-Fa-f]+):', l).group(1))
              for i, l in enumerate(ls)
              if re.match(r'\s*block_[0-9A-Fa-f]+:', l)]
    lis = [p for p, _ in labpos]
    drop = set()
    for i, l in enumerate(ls):
        gm = re.match(r'\s*goto block_([0-9A-Fa-f]+);.*$', l)
        if not gm:
            continue
        j = bisect.bisect_right(lis, i)
        if j >= len(lis) or labpos[j][1] != gm.group(1):
            continue
        if all(_LBL_ONLY_RE.match(ls[k].strip()) or
               not ls[k].strip() or ls[k].strip().startswith('/*') or
               ls[k].strip().startswith('*')
               for k in range(i + 1, labpos[j][0])):
            drop.add(i)
    return '\n'.join(l for i, l in enumerate(ls) if i not in drop)


def _gpr_names(m):
    """Map a numeric gpr index capture to its architectural name."""
    return GPR_NAMES[int(m.group(1))]


_WRAP_MAP = None


_RENAMES = None


def _renames_map():
    """guest addr -> canonical name from game/renames.map (readability authority)."""
    global _RENAMES
    if _RENAMES is not None:
        return _RENAMES
    _RENAMES = {}
    path = os.path.join(ROOT, 'game', 'renames.map')
    try:
        for line in open(path):
            line = line.split('#', 1)[0].strip()
            if not line:
                continue
            a, n = line.split(None, 1)
            _RENAMES[int(a, 16)] = n.strip()
    except OSError:
        pass
    return _RENAMES


def _wrap_name_map():
    """guest addr -> called function name, from src/clean_table.c wrap_* bodies.

    Each `static void wrap_<addr>(CPUState *cpu) { extern RET NAME(...); ... }`
    dispatches guest addr <addr> to NAME (a cps_/cpst_ transliteration or a
    clean-ported function). Used to resolve bare `0x<addr>` references in
    carried-over comments to the function actually entered."""
    global _WRAP_MAP
    if _WRAP_MAP is not None:
        return _WRAP_MAP
    _WRAP_MAP = {}
    path = os.path.join(ROOT, 'src', 'clean_table.c')
    try:
        src = open(path).read()
    except OSError:
        return _WRAP_MAP
    for b in re.split(r'(?=static void wrap_[0-9a-fA-F]+\(CPUState \*cpu\) \{)', src):
        m = re.match(r'static void wrap_([0-9a-fA-F]+)\(CPUState \*cpu\) \{', b)
        if not m:
            continue
        em = re.search(r'extern\s+[\w\s\*]+?\b(\w+)\s*\(', b)
        if em:
            _WRAP_MAP[m.group(1).lower()] = em.group(1)
    return _WRAP_MAP


# Comment-only address refs worth naming: `-> 0xADDR` (also covers the
# `CPS jal -> 0xADDR` tail comments), `continues at 0xADDR`, `jal 0xADDR`.
# None of these patterns can appear in code (`->` is always followed by a
# member name, C has no `jal`), and `guest 0x`/`Address: 0x`/`case 0x`
# conventions are untouched.
_COMMENT_ADDR_RES = [
    re.compile(r'->\s*(0x[0-9A-Fa-f]{8})'),
    re.compile(r'continues at (0x[0-9A-Fa-f]{8})'),
    re.compile(r'\bjal (0x[0-9A-Fa-f]{8})'),
]


def name_comment_targets(text):
    """Resolve bare guest addrs in carried-over comments to callee names."""
    wraps = _wrap_name_map()
    if not wraps:
        return text
    for rx in _COMMENT_ADDR_RES:
        # preserve the matched keyword prefix; only swap the hex token
        text = rx.sub(lambda m: _sub_addr(m, wraps), text)
    # Branch/split dispatches carry '/* CPS taken|j|not taken: split */'
    # with no target name — the callee addr sits in the cpu->pc operand.
    # Append ' -> NAME' when the comment doesn't already name a target.
    def _name_dispatch(m):
        addr = m.group(2)[2:].lower()
        name = wraps.get(addr)
        if not name or '->' in m.group(1).split('/*', 1)[-1]:
            return m.group(0)
        if addr not in name.lower().replace('0x', ''):
            name = f'{name} (0x{addr.upper()})'
        return m.group(1) + ' -> ' + name + m.group(3)
    text = _SPLIT_DISPATCH_RE.sub(_name_dispatch, text)
    return text


# cpu->pc tail-dispatch to a literal addr whose trailing '/* ... */' comment
# doesn't already name a target ('->'). Covers 'CPS taken|j|not taken: split',
# 'fallthrough to split piece', etc. Register-indirect dispatches (jr $ra/v0)
# have no 0x literal and are skipped; 'CPS jal ->' comments already have '->'.
_SPLIT_DISPATCH_RE = re.compile(
    r'(cpu->pc = (0x[0-9A-Fa-f]+)u; return;\s*/\* (?![^*]*->)[^*]*?)(\s*\*/)',
    re.M)


def _sub_addr(m, wraps):
    tok = m.group(1)                      # e.g. '0x8018E4D0'
    addr = tok[2:].lower()
    name = wraps.get(addr)
    if not name:
        return m.group(0)
    if addr not in name.lower().replace('0x', ''):
        name = f'{name} (0x{addr.upper()})'
    return m.group(0)[:m.start(1) - m.start(0)] + name


_LBL_RE = re.compile(r'^\s*(?:block_\w+|case 0x[0-9a-fA-F]+u?)\s*:\s*$')
_DECL_RE = re.compile(
    r'^\s*(?:u?int(?:8|16|32|64)_t|int|char|short|long|bool|unsigned|'
    r'CPUState)\s+\**[A-Za-z_]\w*\s*=')


def fix_label_decls(core):
    """ISO C requires a statement after a label — a 'block_X:'/'case ...:' line
    directly followed by a declaration ('int cond_* = ...') is only a C23
    extension (-Wc23-extensions, hard error on strict pre-C23). Emit an
    explicit null statement so output is valid on any C dialect."""
    ls = core.split('\n')
    fixed = []
    for i, ln in enumerate(ls):
        fixed.append(ln)
        if _LBL_RE.match(ln):
            j = i + 1
            while j < len(ls) and (not ls[j].strip() or
                                   ls[j].strip().startswith('/*') or
                                   ls[j].strip().startswith('*')):
                j += 1
            if j < len(ls) and _DECL_RE.match(ls[j]):
                fixed.append('    ;')
    return '\n'.join(fixed)


def emit_fn(addr):
    """Emit the clean-C wrapper for one guest function address."""
    found = find_body(addr)
    if not found:
        print(f'/* {addr:#x}: no generated body found */', file=sys.stderr)
        return None
    name, body, path = found
    # Embedded entry: addr is not a block label or _cont case but anchors an
    # instruction inside the parent's FIRST block (mid-block jal target).
    # Truncate the first block so execution starts at that instruction —
    # emitting the untruncated parent would run instructions the guest entry
    # point skips (e.g. 0x8019D508 skips func_8019D500's lui/lw prelude).
    has_entry = (f'case 0x{addr:08X}u' in body or f'case 0x{addr:x}u' in body or
                 f'block_{addr:08X}:' in body or f'block_{addr:08x}:' in body)
    if not has_entry:
        tb = _truncate_embedded_entry(body, addr)
        if tb is None:
            print(f'/* {addr:#x}: embedded entry not in first block of '
                  f'{name} — no body emitted */', file=sys.stderr)
            return None
        body = tb
    sym = f'cpst_{addr:08x}' if TIMING else f'cps_{addr:08x}'
    core = _GPR_RE.sub(_gpr_names, transform(body))
    core = rename_temps(core)
    core = fold_idioms(core)
    core = fold_cps_readability(core)
    core = fold_setcc(core)
    core = fold_fallthrough_gotos(core)
    core = name_comment_targets(core)
    core = fix_label_decls(core)
    if 'alias_body' in name:
        # Overlapping-alias bodies take (cpu, entry): the alias-entry
        # switch dispatches on the C param, not cpu->pc. In clean CPS the
        # dispatched addr always arrives in cpu->pc, so bind entry to it
        # before the _cont consumption zeroes cpu->pc. Resume addrs are
        # still caught by the _cont switch first; alias entries fall
        # through to switch(entry) exactly as generated.
        core = '    uint32_t entry = cpu->pc;\n' + core
    canon = _renames_map().get(addr)
    src_name = f'{canon} ({name})' if canon else name
    hdr = (f'\n/* {sym} — clean CPS transliteration of {src_name} (guest {addr:#x})\n'
           f' * from {os.path.basename(path)}. */\n')
    return hdr + f'void {sym}(void)\n{{\n  CPUState *cpu = clean_cpu_state();\n  if (!cpu) return;\n' + core + '\n}\n'


_CPS_MAP = None


def _cps_map_rows():
    """clean_cps.map data rows -> {rhs_symbol: set(piece_addrs)}.
    Comments (# ...) are not rows."""
    global _CPS_MAP
    if _CPS_MAP is not None:
        return _CPS_MAP
    _CPS_MAP = {}
    path = os.path.join(ROOT, 'game', 'clean_cps.map')
    try:
        for line in open(path):
            line = line.split('#', 1)[0].strip()
            if not line:
                continue
            parts = line.split()
            if len(parts) >= 2 and re.fullmatch(r'[0-9a-fA-F]{8}', parts[0]):
                _CPS_MAP.setdefault(parts[1], set()).add(int(parts[0], 16))
    except OSError:
        pass
    return _CPS_MAP


if __name__ == '__main__':
    args = sys.argv[1:]
    if '--timing' in args:
        TIMING = True
        args.remove('--timing')
    if args and args[0] == '--file':
        addrs = [int(a, 16) for a in args[1:]]
        # Dead-on-arrival guard: a transliteration body is only reachable via
        # clean_cps.map rows (RHS == its cps_/cpst_ sym) or an fnmap entry at
        # the guest addr. Warn for row-less addrs so a stale addr list can't
        # silently resurrect the dead-body/comment-stub corpses swept in
        # agent/devin-cdirq-wiring. Still emits — first-time ports add rows
        # after generation.
        rows = _cps_map_rows()
        c_calls = set()
        for cf in glob.glob(os.path.join(ROOT, 'game', '*.c')):
            c_calls.update(re.findall(r'\b(cpst?_\w+)\s*\(', open(cf).read()))
        for a in addrs:
            sym = f'cpst_{a:08x}' if TIMING else f'cps_{a:08x}'
            # sym-reachability, not addr coverage: an fnmap port at the same
            # guest addr does NOT make this transliteration body live.
            if sym not in rows and sym not in c_calls:
                print(f'/* WARNING {a:#x}: {sym} has no clean_cps.map rows '
                      f'and no C callers — dead on arrival */',
                      file=sys.stderr)
        # two passes: emit prototypes for every cps_ sym first (split-piece
        # fallthroughs call siblings defined later in the file).
        fns = []
        syms = []
        for a in addrs:
            r = emit_fn(a)
            if r:
                fns.append(r)
                syms.append(f'cpst_{a:08x}' if TIMING else f'cps_{a:08x}')
        protos = ''.join(f'void {s}(void);\n' for s in syms)
        sys.stdout.write(file_hdr() + protos + ''.join(fns))
    else:
        for a in args:
            addr = int(a, 16)
            r = emit_fn(addr)
            if r:
                print(r)
                print('=' * 60)
