/* psx_bios_backend.c — routing between the runtime and the active BIOS.
 *
 * A build links every recompiled BIOS it ships (bundled OpenBIOS plus a retail
 * image). Each exports one descriptor; this file picks one, publishes it, and
 * owns the symbols that used to be defined by the generated dispatch back when
 * exactly one BIOS was linked.
 *
 * Nothing else had to change: psx_dispatch()/psx_dispatch_call() keep their
 * names here as forwarders, so the game's generated C and all existing runtime
 * call sites are untouched, and psx_bios_image keeps working as a global
 * because it is assigned on selection.
 *
 * Selection policy itself lives in main.cpp (it needs the player's choice and
 * the game config); this file only provides the mechanism.
 */

#include <string.h>

#include "bios_hle.h"
#include "cpu_state.h"
#include "debug_server.h"
#include "psx_bios_backend.h"

/* ── State published to the rest of the runtime ─────────────────────────── */

const PsxBiosBackend *psx_bios_active = 0;

/* Assigned from the active backend. Zeroed until then, which reads as
 * "structurally unavailable" for every field — the documented meaning of 0 in
 * psx_bios_image.h — rather than as stale data from some other image. */
PsxBiosImageInfo psx_bios_image;

const PsxKernelBody *psx_bios_kernel_bodies     = 0;
uint32_t             psx_bios_kernel_body_count = 0;

/* Dispatch nesting depth. Shared dispatch state, not per-image: each generated
 * dispatch used to define its own copy, which is precisely why two of them
 * could not be linked together. */
int g_psx_dispatch_depth = 0;

/* ── Forwarders ─────────────────────────────────────────────────────────────
 *
 * The generated BIOS C defines <STEM>_psx_dispatch; these keep the unprefixed
 * names that ~66 runtime call sites and the game's generated C already use. */

extern void psx_t2trip_probe(CPUState *cpu, uint32_t pc, uint32_t site);

void psx_dispatch(CPUState *cpu, uint32_t addr)
{
    /* Bail-unwind resume (f3117): restore the gpr[]/hi/lo snapshot taken at
     * bail detection before the wild target dispatches — same contract as
     * psx_dispatch_game_compiled. BIOS-range wild targets (e.g. the
     * 0xBFC06694 LoadContext epilogue) resume through here. Gated on
     * !g_psx_call_bail: while the unwind is still in flight this dispatch is
     * an unrelated mid-unwind call (IRQ/exception handler) and must NOT
     * consume the snapshot — only the post-flatten resume may. */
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
    /* changeThreadSubFunction entry probe (BR2 wild-jalr wedge): every
     * dispatch to 0xBFC06634 passes here with the ctx-pointer a0 live.
     * kind 99 logs {a0, s0, ra} into thread_trace — a wild a0 AT ENTRY means
     * caller/resume-side poison; a0 valid here but wild at the jalr means an
     * IRQ inside the function delivered the foreign register file. */
    if (addr == 0xBFC06634u)
        debug_server_log_thread_event(99u, cpu, cpu->gpr[4], cpu->gpr[16], cpu->gpr[31]);
    /* T2 tripwire site 2: dispatch resume into the func_1FC06634 leaders
     * 0xBFC06674/0xBFC06684 (cont_ path) — gpr[] is the just-restored
     * register file (TCB restore / guest RFE / bail unwind). */
    { uint32_t _t2p = addr & 0x1FFFFFFFu;
      if (_t2p == 0x1FC06674u || _t2p == 0x1FC06684u ||
          _t2p == 0x000026C8u || _t2p == 0x1FC206C8u ||
          _t2p == 0x00002934u || _t2p == 0x0000294Cu ||
          _t2p == 0x1FC20908u || _t2p == 0x1FC20920u)
          psx_t2trip_probe(cpu, addr, 2u); }
    if (!psx_bios_active || !psx_bios_active->dispatch) return;
    psx_bios_active->dispatch(cpu, addr);
}

/* psx dispatch call: if (!psx_bios_active || !psx_bios_active->dispatch_call) return */
void psx_dispatch_call(CPUState *cpu, uint32_t addr, uint32_t return_addr)
{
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
    { uint32_t _t2p = addr & 0x1FFFFFFFu;
      if (_t2p == 0x1FC06674u || _t2p == 0x1FC06684u ||
          _t2p == 0x000026C8u || _t2p == 0x1FC206C8u ||
          _t2p == 0x00002934u || _t2p == 0x0000294Cu ||
          _t2p == 0x1FC20908u || _t2p == 0x1FC20920u)
          psx_t2trip_probe(cpu, addr, 2u); }
    if (!psx_bios_active || !psx_bios_active->dispatch_call) return;
    psx_bios_active->dispatch_call(cpu, addr, return_addr);
}

/* ── Selection ──────────────────────────────────────────────────────────── */

const PsxBiosBackend *psx_bios_find(const char *image_id)
{
    if (!image_id) return 0;
    for (uint32_t i = 0; i < psx_bios_registry_count; i++) {
        const PsxBiosBackend *b = psx_bios_registry[i];
        if (b && b->image && b->image->image_id &&
            strcmp(b->image->image_id, image_id) == 0)
            return b;
    }
    return 0;
}

/* psx bios bundled: for (uint32_t i = 0; i < psx_bios_registry_count; i++)  */
const PsxBiosBackend *psx_bios_bundled(void)
{
    for (uint32_t i = 0; i < psx_bios_registry_count; i++) {
        const PsxBiosBackend *b = psx_bios_registry[i];
        if (b && b->image && b->image->image_bundled) return b;
    }
    return 0;
}

/* psx bios activate: if (!backend || !backend->image) return 0 */
int psx_bios_activate(const PsxBiosBackend *backend)
{
    if (!backend || !backend->image) return 0;
    psx_bios_active             = backend;
    psx_bios_image              = *backend->image;
    psx_bios_kernel_bodies      = backend->kernel_bodies;
    psx_bios_kernel_body_count  = backend->kernel_body_count;
    /* Soft-return rematch can switch OPENBIOS ↔ SCPH without process exit.
     * Drop the prior image's call-HLE / boot-skip hook immediately so a
     * sticky SCPH DeliverEvent path cannot run against OpenBIOS ROM bytes
     * before session_reboot re-runs psx_bios_hle_plan + configure. */
    psx_bios_hle_configure(0, 0);
    return 1;
}

/* Is there any image the player could supply, i.e. a linked backend that is
 * NOT the bundled one? Drives whether the launcher shows its BIOS row: with
 * both a bundled and a retail image linked, a player must be able to opt into
 * the retail one (and clear back). */
int psx_bios_has_selectable(void)
{
    for (uint32_t i = 0; i < psx_bios_registry_count; i++) {
        const PsxBiosBackend *b = psx_bios_registry[i];
        if (b && b->image && !b->image->image_bundled) return 1;
    }
    return 0;
}
