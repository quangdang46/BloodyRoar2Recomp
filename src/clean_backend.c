/* clean_backend.c — no-generated PsxGameBackend for SLES-01722 (EU).
 *
 * Replaces generated/SLES_017.22_dispatch.c's backend descriptor when the
 * generated image is not linked (BR2_NO_GENERATED build). Every dispatch
 * still flows through psx_dispatch_game_compiled -> clean_try_dispatch
 * first; addrs with no clean port return 0 here and fall through to the
 * faithful dirty-RAM interpreter via clean_game_text_miss. The entry set
 * below is the frozen k_psx_game_dispatch key column so precise-IRQ
 * handoff (psx_game_is_function_entry) keeps identical semantics.
 */

#include <stdint.h>
#include <string.h>

#include "cpu_state.h"
#include "psx_game_backend.h"
#include "dirty_ram_interp.h"

#include "clean_backend_entries.h"

#define BR2EU_TEXT_LO_PHYS 0x0011E800u
#define BR2EU_TEXT_HI_PHYS 0x001BF000u

static int br2eu_clean_address_in_text(uint32_t addr)
{
    uint32_t phys = addr & 0x1FFFFFFFu;
    return phys >= BR2EU_TEXT_LO_PHYS && phys < BR2EU_TEXT_HI_PHYS;
}

/* No generated bodies exist: every compiled-dispatch miss returns 0 so the
 * caller's clean_game_text_miss path interprets live guest RAM. */
static int br2eu_clean_dispatch_compiled(CPUState *cpu, uint32_t addr)
{
    (void)cpu; (void)addr;
    return 0;
}

static int br2eu_clean_is_function_entry(uint32_t addr)
{
    /* k_clean_backend_entries is sorted; binary search. Continuation pcs
     * are included exactly as the retired dispatch table listed them. */
    uint32_t lo = 0, hi = (uint32_t)(sizeof(k_clean_backend_entries) /
                                     sizeof(k_clean_backend_entries[0]));
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        uint32_t v = k_clean_backend_entries[mid];
        if (v < addr) lo = mid + 1;
        else if (v > addr) hi = mid;
        else return 1;
    }
    return 0;
}

/* native_ok gates whether psx_dispatch_game_compiled runs at all (clean
 * ports live behind it). In-text + non-dirty pages keep that path open;
 * dirty/diverged pages report 0 so live RAM is interpreted instead. */
static int br2eu_clean_text_native_ok(uint32_t addr)
{
    uint32_t phys = addr & 0x1FFFFFFFu;
    if (!br2eu_clean_address_in_text(addr)) return 0;
    return !dirty_ram_is_dirty(phys);
}

static int br2eu_clean_text_native_ok_full(uint32_t addr)
{
    return br2eu_clean_text_native_ok(addr);
}

static void br2eu_clean_cps_mark(void)
{
    extern int g_psx_cps_mode;
    g_psx_cps_mode = 1;
}

#if defined(_MSC_VER)
#pragma section(".CRT$XCU", read)
__declspec(allocate(".CRT$XCU")) static void (*br2eu_clean_cps_mark_ctor)(void) = br2eu_clean_cps_mark;
#else
__attribute__((constructor)) static void br2eu_clean_cps_mark_ctor(void) { br2eu_clean_cps_mark(); }
#endif

const PsxGameBackend br2eu_clean_psx_game_backend = {
    "SLES_017.22",
    "SLES-01722",
    0x8011E800u,
    0x80126178u,
    0x000A0800u,
    "5b72f1bcc61605c96f418b32d3650025fdd331d4ed38061e7f398f267cf9d971",
    br2eu_clean_address_in_text,
    br2eu_clean_dispatch_compiled,
    br2eu_clean_is_function_entry,
    br2eu_clean_text_native_ok,
    br2eu_clean_text_native_ok_full,
};

static void br2eu_clean_backend_ctor(void)
{
    psx_game_backend_register(&br2eu_clean_psx_game_backend);
}

#if defined(_MSC_VER)
#pragma section(".CRT$XCU", read)
__declspec(allocate(".CRT$XCU")) static void (*br2eu_clean_backend_ctor_p)(void) = br2eu_clean_backend_ctor;
#else
__attribute__((constructor)) static void br2eu_clean_backend_ctor_attr(void) { br2eu_clean_backend_ctor(); }
#endif
