# Kernel bless patch 3 — runtime-installed words baked into openbios.bin

Commit: `4250c6b8` on `agent/devin-fb-nogen` (pushed to `mine`).

## Finding

`dirty_ram_stats.per_pc` low-phys rows (0x2818, 0x2914–0x2964, ~90M interp
insns per soak) were NOT game code and NOT unported functions — they were
the relocated OpenBIOS kernel executing through `kernel_bless`-mismatched
function bodies. The kernel proper was already native (204 clean bless
entries, 20.4M native hits on :4621); only functions whose RAM bytes the
kernel overwrites at runtime fell back to interp wholesale.

Word-level diff of a full 64 KiB post-boot kernel RAM dump
(`0x80000000–0x8000FFFF`, instance :4621) vs the "Kernel ramtext" copy-window
source in `openbios.bin` found exactly **6 differing words**, all
byte-identical across three independent instances (:4612/:4614/:4621 —
different uptimes, post-SMRAM soak):

| phys | rom file off | live word | role |
|------|--------------|-----------|------|
| 0x281C | 0x207F0 | `0000023c` | call-gate stub: `lui v0,0` |
| 0x2820 | 0x207F4 | `54354224` | `addiu v0,v0,0x3554` |
| 0x2824 | 0x207F8 | `09f84000` | `jalr ra,v0` — inside func_00002810 |
| 0x45FC | 0x225D0 | `ec450000` | runtime table ptr 0x000045EC — func_000045A4 |
| 0x460C | 0x225E0 | `fc450000` | runtime table ptr 0x000045FC |
| 0x461C | 0x225F0 | `0c460000` | runtime table ptr 0x0000460C |

## Fix

`psxrecomp/bios/openbios.bin` LOCAL PATCH 3 (documented in
`psxrecomp/bios/OpenBIOS.toml` alongside patches 1–2, sha256 chain
updated): the six words are baked into the ramtext source. The kernel
rewrites the same values at boot, so live RAM is identical whether the
install routine runs or not; `kernel_bless` verifies CLEAN post-install
and both functions dispatch native.

## Verification (:4622, no-gen build)

- Boot → attract (`gs=6`) normal; versus_fight_mash: FIGHT REACHED
  frame=42670, LEFT FIGHT frame=49608, next round cycling.
- `kernel_bless`: entries=908 clean=208 **mismatch=0** (was 9),
  invalidations=4 stable.
- `dirty_ram_stats`: insns_run ~4.3k/sec in attract; the 0x2818/0x29xx
  cluster is gone from per_pc entirely.
- `native_hits` kernel dispatches: +3.5M in 90 s of attract.

## Residual interp (known, bounded)

Exception-vector gates at phys 0xA0/0xB0/0xC0 (~2–3 insns each, ~1.4k
calls/sec in attract, ext_ra=game code 0x8019AA9C) sit BELOW the bless
window `[0x500,0x4BA0)` — they are individually runtime-installed stubs
copied from scattered ROM offsets (phys 0x80←rom 0x6950, 0xA0←0x6960,
0xB0←0x6970, 0xC0←0x6980), not a contiguous copy, so they need either
multiple copy windows or a sub-0x500 bless range — framework work, not a
per-game patch. Correctness is unaffected (rule 18 interp is faithful);
this is pure host-side dispatch overhead.

## Follow-up: OpenBIOS A0/B0/C0 gate native path (c3b3bd5e)

The residual vector gates turned out to be the SAME class the emitter
already fast-paths for retail BIOS — `psx_bios_try_native_call_stub` —
but OpenBIOS installs a different shape at phys 0xA0/0xB0/0xC0:

    addiu t0,zero,imm   (li t0,target; absolute per-vector handler)
    jr t0
    nop ; nop

Added as a second byte-guarded shape in `full_function_emitter.cpp`
(fails closed to dirty_ram_interp on any deviation; retail path
untouched). Decode trap hit during bring-up: the insn is
`addiu t0,zero,imm` (rs=$zero), NOT `addiu t0,a0,imm` — an earlier draft
read rs wrong and FATAL'd at frame 1; caught via psx_last_run_report.

Verified on :4622 (no-gen, versus demo live): `insns_run=0`,
`blocks_run=0`, `text_insns=0`, `kernel_bless mismatch=0` — the
dirty-RAM interpreter executes zero instructions on the exercised path.
