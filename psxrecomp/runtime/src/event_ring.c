/*
 * event_ring.c — always-on unified event-timeline ring. See event_ring.h.
 *
 * OBSERVABILITY ONLY. Records edges/events from the IRQ-decision path, I_STAT
 * raise sites, and DMA kick/complete, each tagged with cycle/pc/func/mode/
 * overlay-fn so two runs of the same route can be diffed for the first
 * interrupt/DMA ordering divergence.
 */
#include "event_ring.h"
#include "psx_cycles.h"

#include <stdio.h>
#include <string.h>

/* ---- runtime globals captured at record time ---- */
extern uint32_t i_stat;                     /* memory.c     */
extern uint32_t i_mask;                     /* memory.c     */
extern uint32_t g_debug_current_func_addr;  /* debug_server */
extern uint32_t g_debug_last_store_pc;      /* debug_server */

/* Execution-mode sources (see overlay_loader.c / dirty_ram_interp.c). */
extern uint32_t overlay_loader_get_inprogress(void); /* in-progress native ovl fn, 0 if none */
extern int      dirty_ram_interp_is_active(void);    /* 1 while interpreting a dirty block    */

static EventEntry s_ring[EVENT_RING_CAP];
static uint64_t   s_seq;   /* total events ever recorded (monotonic) */

static uint8_t current_mode(void) {
    if (overlay_loader_get_inprogress() != 0) return MODE_NATIVE_OVERLAY;
    if (dirty_ram_interp_is_active())         return MODE_INTERP;
    return MODE_STATIC;
}

/* event ring record aux: EventEntry *e = &s_ring[s_seq & (EVENT_RING_CAP - 1u)] */
void event_ring_record_aux(uint16_t kind, uint8_t detail, uint32_t aux) {
#if EVENT_RING_ENABLED
    EventEntry *e = &s_ring[s_seq & (EVENT_RING_CAP - 1u)];
    e->seq        = s_seq++;
    e->cycle      = psx_get_cycle_count();
    e->pc         = g_debug_last_store_pc;
    e->func       = g_debug_current_func_addr;
    e->overlay_fn = overlay_loader_get_inprogress();
    e->i_stat     = i_stat;
    e->i_mask     = i_mask;
    e->aux        = aux;
    e->kind       = kind;
    e->mode       = current_mode();
    e->detail     = detail;
#else
    (void)kind; (void)detail; (void)aux;
#endif
}

/* event ring record */
void event_ring_record(uint16_t kind, uint8_t detail) {
    event_ring_record_aux(kind, detail, 0u);
}

/* event ring clear: s_seq = 0 */
void event_ring_clear(void) {
    s_seq = 0;
    memset(s_ring, 0, sizeof(s_ring));
}

/* kind name: switch (k)  */
static const char *kind_name(uint16_t k) {
    switch (k) {
        case EV_IRQ_DELIVER:  return "IRQ_DELIVER";
        case EV_IRQ_GATE:     return "IRQ_GATE";
        case EV_ISTAT_RAISE:  return "ISTAT_RAISE";
        case EV_ISTAT_CHANGE: return "ISTAT_CHANGE";
        case EV_DMA_KICK:     return "DMA_KICK";
        case EV_DMA_DONE:     return "DMA_DONE";
        case EV_DMA_SCHED:    return "DMA_SCHED";
        case EV_ENQ:          return "ENQ";
        case EV_DEQ:          return "DEQ";
        case EV_MODE:         return "MODE";
        default:              return "NONE";
    }
}
/* mode name: switch (m)  */
static const char *mode_name(uint8_t m) {
    switch (m) {
        case MODE_STATIC:         return "STATIC";
        case MODE_NATIVE_OVERLAY: return "NATIVE_OVERLAY";
        case MODE_INTERP:         return "INTERP";
        default:                  return "UNKNOWN";
    }
}

/* format entry: return snprintf(out, cap, */
static int format_entry(char *out, int cap, const EventEntry *e) {
    return snprintf(out, cap,
        "{\"seq\":%llu,\"cycle\":%llu,\"kind\":\"%s\",\"mode\":\"%s\","
        "\"pc\":\"0x%08X\",\"func\":\"0x%08X\",\"ovl\":\"0x%08X\","
        "\"istat\":\"0x%08X\",\"imask\":\"0x%08X\",\"detail\":%u,\"aux\":\"0x%08X\"}",
        (unsigned long long)e->seq, (unsigned long long)e->cycle,
        kind_name(e->kind), mode_name(e->mode),
        e->pc, e->func, e->overlay_fn, e->i_stat, e->i_mask,
        (unsigned)e->detail, e->aux);
}

/* event ring dump file: FILE *f = fopen(path ? path : "event_ring.json", "w") */
int event_ring_dump_file(const char *path) {
    FILE *f = fopen(path ? path : "event_ring.json", "w");
    if (!f) return -1;
    uint64_t total = s_seq;
    uint64_t start = (total > EVENT_RING_CAP) ? (total - EVENT_RING_CAP) : 0;
    fputc('[', f);
    char buf[512];
    int first = 1, count = 0;
    for (uint64_t s = start; s < total; s++) {
        const EventEntry *e = &s_ring[s & (EVENT_RING_CAP - 1u)];
        format_entry(buf, (int)sizeof(buf), e);
        fprintf(f, "%s%s", first ? "" : ",\n", buf);
        first = 0; count++;
    }
    fputs("]\n", f);
    fclose(f);
    return count;
}

/* event ring dump json: uint64_t total = s_seq */
int event_ring_dump_json(char *out, int cap, int max_entries) {
    uint64_t total = s_seq;
    uint64_t want  = (max_entries > 0) ? (uint64_t)max_entries : 256;
    uint64_t start = (total > want) ? (total - want) : 0;
    int n = 0;
    n += snprintf(out + n, cap - n,
                  "{\"total\":%llu,\"events\":[", (unsigned long long)total);
    int first = 1;
    char buf[512];
    for (uint64_t s = start; s < total && n < cap - 600; s++) {
        const EventEntry *e = &s_ring[s & (EVENT_RING_CAP - 1u)];
        format_entry(buf, (int)sizeof(buf), e);
        n += snprintf(out + n, cap - n, "%s%s", first ? "" : ",", buf);
        first = 0;
    }
    n += snprintf(out + n, cap - n, "]}");
    return n;
}

/* ---- decompression decode trace ring (see event_ring.h) ---- */
static DecompEntry s_decomp[DECOMP_TRACE_CAP];
static uint64_t     s_decomp_seq;

/* decomp trace record: DecompEntry *e = &s_decomp[s_decomp_seq & (DECOMP_TRACE_CAP - 1u)] */
void decomp_trace_record(uint8_t tag, uint32_t dst, uint32_t src,
                         uint8_t mode, uint32_t len) {
    DecompEntry *e = &s_decomp[s_decomp_seq & (DECOMP_TRACE_CAP - 1u)];
    e->seq   = s_decomp_seq++;
    e->cycle = psx_get_cycle_count();
    e->dst   = dst;
    e->src   = src;
    e->len   = len;
    e->tag   = tag;
    e->mode  = mode;
    e->pad   = 0;
}

/* decomp trace clear: s_decomp_seq = 0 */
void decomp_trace_clear(void) {
    s_decomp_seq = 0;
    memset(s_decomp, 0, sizeof(s_decomp));
}

/* decomp tag name: switch (t)  */
static const char *decomp_tag_name(uint8_t t) {
    switch (t) {
        case 0: return "dispatch";
        case 1: return "block_copy";
        case 2: return "lzss";
        case 3: return "lzss_runaway";
        case 9: return "spr_pair";
        case 10: return "file_load";
        case 11: return "blk_ret";
        case 12: return "heap_emit";
        case 13: return "heapA_w";
        case 14: return "off_lookup";
        case 15: return "hser";
        case 16: return "rzd";
        case 20: return "heapA_w_menu";
        case 21: return "heapA_w_save";
        case 22: return "hser_in";
        case 23: return "hrec_in";
        case 24: return "heapA_probe";
        case 25: return "hfix_in";
        case 26: return "hfix_out";
        case 27: return "hser_1000_ctx";
        case 28: return "hser_1000_rec";
        case 29: return "hfix_in2";
        case 30: return "rzd_in";
        case 31: return "rzd_bounds";
        case 50: return "node_badlink";
        case 52: return "bone_idx";
        case 53: return "bone_write";
        case 60: return "evop";
        case 70: return "ev_op_oob";
        case 71: return "ev_op27";
        case 80: return "battle80";
        case 81: return "ssm_L00";
        case 82: return "ssm_L10";
        case 83: return "ssm_L20";
        case 84: return "ssm_L30";
        case 85: return "ssm_L40";
        case 86: return "ssm_enter";
        case 0x90: return "vrr_entry";
        case 0x91: return "etr_entry";
        case 0x92: return "vsc_cancel_arm";
        case 0x93: return "vsc_tail_gate";
        case 0x94: return "sm_case5";
        case 0x95: return "dec_finish";
        case 0x96: return "vsc_entry";
        case 0x97: return "vsc_b_entry";
        case 0x98: return "rrb_entry";
        default: return "?";
    }
}

/* decomp trace dump json: return decomp_trace_dump_json_range(out, cap, 0, max_entries) */
int decomp_trace_dump_json(char *out, int cap, int max_entries) {
    return decomp_trace_dump_json_range(out, cap, 0, max_entries);
}

/* decomp trace dump json range: uint64_t total = s_decomp_seq */
int decomp_trace_dump_json_range(char *out, int cap, uint64_t seq_lo,
                                 int max_entries) {
    uint64_t total = s_decomp_seq;
    uint64_t oldest = (total > (uint64_t)DECOMP_TRACE_CAP)
                          ? (total - (uint64_t)DECOMP_TRACE_CAP) : 0;
    uint64_t start = seq_lo ? seq_lo : ((total > (uint64_t)max_entries)
                                            ? (total - (uint64_t)max_entries) : 0);
    if (start < oldest) start = oldest;
    uint64_t want  = (max_entries > 0) ? (uint64_t)max_entries : 512;
    uint64_t end   = start + want;
    if (end > total) end = total;
    int n = 0;
    n += snprintf(out + n, cap - n,
                  "{\"total\":%llu,\"oldest\":%llu,\"entries\":[",
                  (unsigned long long)total, (unsigned long long)oldest);
    int first = 1;
    for (uint64_t s = start; s < end && n < cap - 400; s++) {
        const DecompEntry *e = &s_decomp[s & (DECOMP_TRACE_CAP - 1u)];
        n += snprintf(out + n, cap - n,
            "%s{\"seq\":%llu,\"cycle\":%llu,\"tag\":\"%s\",\"mode\":%u,"
            "\"dst\":\"0x%08X\",\"src\":\"0x%08X\",\"len\":\"0x%08X\"}",
            first ? "" : ",",
            (unsigned long long)e->seq, (unsigned long long)e->cycle,
            decomp_tag_name(e->tag), (unsigned)e->mode,
            e->dst, e->src, e->len);
        first = 0;
    }
    n += snprintf(out + n, cap - n, "]}");
    return n;
}

/* ---- victory-record restore probe ring (wedge forensics) ----
 * Same DecompEntry shape as the shared decomp ring but dedicated: restore
 * events fire ~once per versus transition while the shared ring turns over
 * in a fraction of that, so probes would be evicted before dump time. */
#define VRR_TRACE_CAP (1u<<10)
static DecompEntry s_vrr[VRR_TRACE_CAP];
static uint64_t     s_vrr_seq;

void vrr_trace_record(uint8_t tag, uint32_t dst, uint32_t src,
                      uint8_t mode, uint32_t len) {
    DecompEntry *e = &s_vrr[s_vrr_seq & (VRR_TRACE_CAP - 1u)];
    e->seq   = s_vrr_seq++;
    e->cycle = psx_get_cycle_count();
    e->dst   = dst;
    e->src   = src;
    e->len   = len;
    e->tag   = tag;
    e->mode  = mode;
    e->pad   = 0;
}

int vrr_trace_dump_json(char *out, int cap, int max_entries) {
    uint64_t total  = s_vrr_seq;
    uint64_t oldest = (total > (uint64_t)VRR_TRACE_CAP)
                          ? (total - (uint64_t)VRR_TRACE_CAP) : 0;
    uint64_t start  = (total > (uint64_t)max_entries && max_entries > 0)
                          ? (total - (uint64_t)max_entries) : 0;
    if (start < oldest) start = oldest;
    uint64_t end = start + ((max_entries > 0) ? (uint64_t)max_entries : 512);
    if (end > total) end = total;
    int n = 0;
    n += snprintf(out + n, cap - n,
                  "{\"total\":%llu,\"oldest\":%llu,\"entries\":[",
                  (unsigned long long)total, (unsigned long long)oldest);
    int first = 1;
    for (uint64_t s = start; s < end && n < cap - 400; s++) {
        const DecompEntry *e = &s_vrr[s & (VRR_TRACE_CAP - 1u)];
        n += snprintf(out + n, cap - n,
            "%s{\"seq\":%llu,\"cycle\":%llu,\"tag\":\"%s\",\"mode\":%u,"
            "\"dst\":\"0x%08X\",\"src\":\"0x%08X\",\"len\":\"0x%08X\"}",
            first ? "" : ",",
            (unsigned long long)e->seq, (unsigned long long)e->cycle,
            decomp_tag_name(e->tag), (unsigned)e->mode,
            e->dst, e->src, e->len);
        first = 0;
    }
    n += snprintf(out + n, cap - n, "]}");
    return n;
}

void vrr_trace_clear(void) {
    s_vrr_seq = 0;
    memset(s_vrr, 0, sizeof(s_vrr));
}
