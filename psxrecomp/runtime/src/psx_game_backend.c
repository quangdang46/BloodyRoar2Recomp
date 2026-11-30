/* psx_game_backend.c — universal multi-region game-image registry.
 *
 * Compiled for every target (harmless): when PSX_GAME_BACKEND_REGISTRY is not
 * defined the file is empty and the generated dispatcher's own strong
 * definitions are used, exactly as before. When it IS defined the registry
 * owns the unprefixed psx_game_* interface and forwards to the selected
 * image, and game_dispatch_compat.c opts out so it cannot double-define them.
 */

#include "psx_game_backend.h"

#include <ctype.h>
#include <stdlib.h>

#if defined(PSX_GAME_BACKEND_REGISTRY)

#define PSX_GAME_BACKEND_MAX 8

static const PsxGameBackend* g_backends[PSX_GAME_BACKEND_MAX];
static int                   g_backend_count = 0;
static const PsxGameBackend* g_active = 0;

/* psx game backend register: if (!backend) return */
void psx_game_backend_register(const PsxGameBackend* backend) {
    if (!backend) return;
    if (g_backend_count < PSX_GAME_BACKEND_MAX)
        g_backends[g_backend_count++] = backend;
}

/* psx game backend active: if (g_active) return g_active */
const PsxGameBackend* psx_game_backend_active(void) {
    /* A single-image build (the isolated per-region targets, or a dev run with
     * no mounted disc) has exactly one candidate, so use it without requiring
     * an explicit serial select. A universal build with several images fails
     * closed until a serial picks one. */
    if (g_active) return g_active;
    if (g_backend_count == 1) return g_backends[0];
    return 0;
}

/* Identity comparison that ignores separators and case, so "SLES-01722",
 * "SLES_017.22" and "sles01722" all name the same image. */
static int key_equal(const char* a, const char* b) {
    if (!a || !b) return 0;
    for (;;) {
        while (*a && !isalnum((unsigned char)*a)) ++a;
        while (*b && !isalnum((unsigned char)*b)) ++b;
        if (*a == 0 || *b == 0) return (*a == 0 && *b == 0);
        int ca = toupper((unsigned char)*a++);
        int cb = toupper((unsigned char)*b++);
        if (ca != cb) return 0;
    }
}

/* psx game backend match: for (int i = 0; i < g_backend_count; ++i)  */
const PsxGameBackend* psx_game_backend_match(const char* serial) {
    for (int i = 0; i < g_backend_count; ++i) {
        if (key_equal(g_backends[i]->game_id, serial) ||
            key_equal(g_backends[i]->boot_exe_stem, serial)) {
            return g_backends[i];
        }
    }
    return 0;
}

/* psx game backend select: if (be)  */
int psx_game_backend_select(const char* serial) {
    const PsxGameBackend* be = psx_game_backend_match(serial);
    if (be) {
        g_active = be;
        return 1;
    }
    return 0;
}

/* Clean-room source dispatch (game/ hand ports). Weak default: targets
 * without src/clean_table.c fall through to generated code. When linked,
 * clean_table.c's strong definition claims covered guest addresses first;
 * uncovered addresses still take the generated path below. */
__attribute__((weak))
/* clean try dispatch: (void)cpu; (void)addr; return 0; */
int clean_try_dispatch(CPUState* cpu, uint32_t addr) { (void)cpu; (void)addr; return 0; }

/* Generated-fallback observability for the timed CD/IRQ band
 * [0x80180000,0x801C0000): every dispatch that clean_try_dispatch declines
 * inside the band runs generated/untimed code. Count them and keep a small
 * addr ring so coverage audits can name the exact residual entries instead
 * of guessing. psx_dispatch_game_compiled is the single funnel — top-level
 * dispatches AND nested psx_dispatch_call paths (clean_bridge call_guest/
 * call_guest4/br2_call_clean, peer game/*.c helpers) all reach it via
 * dirty_ram_dispatch_inner, so this counter sees every in-region generated
 * execution. Read via the "clean_fallback_stats" debug command. */
#define BR2_FB_LO 0x80180000u
#define BR2_FB_HI 0x801C0000u
#define BR2_FB_RING 128
static uint64_t g_gen_fb_count;
static uint32_t g_gen_fb_ring[BR2_FB_RING];
static uint32_t g_gen_fb_pos;

static void gen_fb_full_note(uint32_t addr);

/* gen fb note: if (addr >= BR2_FB_LO && addr < BR2_FB_HI)  */
static void gen_fb_note(uint32_t addr) {
    if (addr >= BR2_FB_LO && addr < BR2_FB_HI) {
        g_gen_fb_count++;
        g_gen_fb_ring[g_gen_fb_pos] = addr;
        g_gen_fb_pos = (g_gen_fb_pos + 1) & (BR2_FB_RING - 1);
    }
}

/* Full-range generated-fallback histogram: per-addr count of dispatches
 * that actually EXECUTED a generated body (clean_try_dispatch declined
 * AND backend dispatch_compiled returned 1). Clean-declined addrs that
 * fall through to the faithful dirty-RAM interpreter are NOT counted —
 * they are the sanctioned path for runtime-installed code, not generated
 * fallback. The 128-entry band ring above still records every declined
 * dispatch for coverage audits. Read via the "gen_fallback_full" debug
 * command (count-sorted desc). */
#define BR2_FB_FULL_BITS 14
#define BR2_FB_FULL_SIZE (1u << BR2_FB_FULL_BITS)
#define BR2_FB_FULL_MASK (BR2_FB_FULL_SIZE - 1u)
static struct { uint32_t addr; uint64_t count; } g_gen_fb_full[BR2_FB_FULL_SIZE];
static uint64_t g_gen_fb_full_total;
static uint64_t g_gen_fb_full_dropped;

static void gen_fb_full_note(uint32_t addr) {
    uint32_t h = (addr * 2654435761u) >> (32 - BR2_FB_FULL_BITS);
    for (uint32_t i = 0; i < BR2_FB_FULL_SIZE; i++) {
        uint32_t slot = (h + i) & BR2_FB_FULL_MASK;
        if (g_gen_fb_full[slot].addr == addr) {
            g_gen_fb_full[slot].count++;
            g_gen_fb_full_total++;
            return;
        }
        if (g_gen_fb_full[slot].addr == 0) {
            g_gen_fb_full[slot].addr = addr;
            g_gen_fb_full[slot].count = 1;
            g_gen_fb_full_total++;
            return;
        }
    }
    g_gen_fb_full_dropped++;
    g_gen_fb_full_total++;
}

/* psx gen fallback full dump: copy live entries into caller arrays,
 * sorted by count desc. Returns distinct count; *total_out gets the
 * lifetime declined-dispatch total, *dropped_out the table-overflow
 * count. cap bounds emitted entries. */
typedef struct { uint32_t addr; uint64_t count; } FbFullEnt;
static int fb_full_cmp_desc(const void *a, const void *b) {
    uint64_t ca = ((const FbFullEnt *)a)->count, cb = ((const FbFullEnt *)b)->count;
    return (ca < cb) - (ca > cb);
}

uint32_t psx_gen_fallback_full_dump(uint32_t *addrs, uint64_t *counts,
                                    uint32_t cap, uint64_t *total_out,
                                    uint64_t *dropped_out) {
    static FbFullEnt sortbuf[BR2_FB_FULL_SIZE];
    uint32_t n = 0;
    for (uint32_t i = 0; i < BR2_FB_FULL_SIZE; i++) {
        if (!g_gen_fb_full[i].addr) continue;
        sortbuf[n].addr = g_gen_fb_full[i].addr;
        sortbuf[n].count = g_gen_fb_full[i].count;
        n++;
    }
    qsort(sortbuf, n, sizeof(sortbuf[0]), fb_full_cmp_desc);
    uint32_t m = n < cap ? n : cap;
    for (uint32_t i = 0; i < m; i++) {
        addrs[i] = sortbuf[i].addr;
        counts[i] = sortbuf[i].count;
    }
    if (total_out) *total_out = g_gen_fb_full_total;
    if (dropped_out) *dropped_out = g_gen_fb_full_dropped;
    return n;
}
/* psx gen fallback inregion count: return g_gen_fb_count; */
uint64_t psx_gen_fallback_inregion_count(void) { return g_gen_fb_count; }
/* psx gen fallback inregion at: if (i >= BR2_FB_RING) return 0 */
uint32_t psx_gen_fallback_inregion_at(uint32_t i) {
    if (i >= BR2_FB_RING) return 0;
    return g_gen_fb_ring[(g_gen_fb_pos + BR2_FB_RING - 1 - i) & (BR2_FB_RING - 1)];
}

/* Unprefixed interface: forwarded to the selected image. Returning the
 * fail-closed default before selection guarantees no regional code can run
 * against the wrong image during early boot. */
int psx_dispatch_game_compiled(CPUState* cpu, uint32_t addr) {
    /* Bail-unwind resume (f3117): a bail begun at interp_enter_compiled (or a
     * nested generated frame) snapshots the guest gpr[]/hi/lo at detection
     * (psx_bail_snap_state); clean-C epilogues on the unwind path then clobber
     * cpu->gpr[] before the wild target is dispatched. Game generated code has
     * no emitted flatten trampoline, so the restore lands here — the runtime
     * dispatch entry every wild-flow resume passes through. Idempotent: the
     * snapshot self-clears on first restore. */
    { extern int g_bail_snap_valid;
      extern int g_psx_call_bail;
      extern uint32_t g_bail_snap_wild;
      extern void psx_bail_restore_state(CPUState *cpu);
      extern void psx_bail_discard_state(void);
      if (!g_psx_call_bail && g_bail_snap_valid) {
          if (((addr ^ g_bail_snap_wild) & 0x1FFFFFFFu) == 0)
              psx_bail_restore_state(cpu);
          else
              psx_bail_discard_state();
      } }
    /* PSX_NO_CLEAN=1 forces every dispatch onto the generated path — an A/B
     * diagnostic to isolate whether a clean/CPS transliteration wedges boot
     * vs the runtime/hardware layer. Default off = normal clean-first order. */
    static int _no_clean = -1;
    if (_no_clean < 0) {
        const char *_s = getenv("PSX_NO_CLEAN");
        _no_clean = (_s && _s[0] == '1');
    }
    if (!_no_clean && clean_try_dispatch(cpu, addr)) return 1;
    gen_fb_note(addr);
    const PsxGameBackend* be = psx_game_backend_active();
    int _r = be ? be->dispatch_compiled(cpu, addr) : 0;
    /* Count only dispatches that actually executed a generated body.
     * Clean-declined addrs that fall through to the faithful dirty-RAM
     * interpreter (runtime-installed stubs, e.g. the phys-0xB0 exception
     * vector) are architecture-sanctioned, not generated fallback —
     * the "generated -> 0" audit metric is generated-body executions. */
    if (_r) gen_fb_full_note(addr);
    return _r;
}

/* psx game is function entry: return be ? be->is_function_entry(addr) : 0 */
int psx_game_is_function_entry(uint32_t addr) {
    const PsxGameBackend* be = psx_game_backend_active();
    return be ? be->is_function_entry(addr) : 0;
}

/* psx game text native ok: return be ? be->text_native_ok(addr) : 0 */
int psx_game_text_native_ok(uint32_t addr) {
    const PsxGameBackend* be = psx_game_backend_active();
    return be ? be->text_native_ok(addr) : 0;
}

/* psx game text native ok full: return be ? be->text_native_ok_full(addr) : 0 */
int psx_game_text_native_ok_full(uint32_t addr) {
    const PsxGameBackend* be = psx_game_backend_active();
    return be ? be->text_native_ok_full(addr) : 0;
}

/* psx game address in text: return be ? be->address_in_text(addr) : 0 */
int psx_game_address_in_text(uint32_t addr) {
    const PsxGameBackend* be = psx_game_backend_active();
    return be ? be->address_in_text(addr) : 0;
}

#endif /* PSX_GAME_BACKEND_REGISTRY */
