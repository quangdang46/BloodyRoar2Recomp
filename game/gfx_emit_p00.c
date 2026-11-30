#include <stdint.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "cpu_state.h"

extern void *guest_at(uint32_t addr);
extern uint32_t guest_of(const void *p);
extern CPUState *clean_cpu_state(void);
extern uint32_t br2_ld32(uint32_t a);
extern void     br2_st32(uint32_t a, uint32_t v);
extern uint8_t  br2_ld8(uint32_t a);
extern uint16_t br2_ld16(uint32_t a);
extern void     br2_st8(uint32_t a, uint8_t v);
extern void     br2_st16(uint32_t a, uint16_t v);
extern int      psx_ws_cull_sltiu(uint32_t sx, uint32_t imm);
extern uint32_t br2_call_generated(uint32_t addr, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3);
extern void     psx_check_interrupts_at(CPUState *cpu, uint32_t resume_pc);
extern void     gte_precision_store_word(uint32_t addr, uint8_t reg);
extern int      br2_bail_pending(void);
extern int      clean_try_dispatch(CPUState *cpu, uint32_t addr);
extern void     psx_dispatch_call(CPUState *cpu, uint32_t target_addr,
                                  uint32_t return_addr);
extern uint32_t prim_persp_ot_emit(uint32_t cur, uint32_t ot, uint32_t count,
                                   uint32_t delta, uint32_t in_stride,
                                   uint32_t out_stride);

#define DB16(a) (*(uint16_t *)guest_at(a))
#define DB32(a) (*(uint32_t *)guest_at(a))

/* MIPS GPR names — file-local aliases for cpu->gpr[N] (readability).
 * px_jal uses saved_ locals; host params renamed hN/xN to avoid
 * colliding with a0..a3/t6..t8. */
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

static void swl_guest(uint32_t addr, uint32_t v)
{
  uint32_t al = addr & ~3u;
  uint32_t w = DB32(al);
  switch (addr & 3u) {
  case 0: w = (w & 0xFFFFFF00u) | (v >> 24); break;
  case 1: w = (w & 0xFFFF0000u) | (v >> 16); break;
  case 2: w = (w & 0xFF000000u) | (v >> 8);  break;
  default: w = v; break;
  }
  DB32(al) = w;
}

/* px_jal — faithful guest `jal`/`jalr` from clean C: dispatch the callee
 * synchronously (clean port when one exists, generated body otherwise),
 * return its v0 in gpr[2]. Same contract as recon_80138.c's wb_jal /
 * recon_8015.c's md_jal: CPS callees tail-dispatch mid-chain, so
 * br2_clean_call_drive keeps stepping cpu->pc until the coroutine
 * returns to the link. Caller sets a0-a3/t0 in gpr[] beforehand (jalr
 * target already in $t0, exactly like the guest). */
static uint32_t px_jal(CPUState *cpu, uint32_t fn, uint32_t link)
{
    /* saved_* locals: names avoid the file's MIPS-GPR #define aliases */
    uint32_t saved_ra, saved_pc, saved_sp;
    if (!cpu || fn == 0) return 0;
    if (br2_bail_pending()) return v0;
    saved_ra = ra; saved_pc = cpu->pc; saved_sp = sp;
    uint32_t cs[10];
    br2_cs_save(cpu, cs);
    ra = link;
    if (clean_try_dispatch(cpu, fn)) {
        extern void br2_clean_call_drive(CPUState *, uint32_t);
        br2_clean_call_drive(cpu, link);
        if (br2_bail_pending()) return v0;
        uint32_t r = v0;
        ra = saved_ra; cpu->pc = saved_pc;
        br2_cs_restore(cpu, cs);
        return r;
    }
    psx_dispatch_call(cpu, fn, link);
    if (br2_bail_pending()) return v0;
    sp = saved_sp;
    {
        uint32_t r = v0;
        ra = saved_ra; cpu->pc = saved_pc;
        br2_cs_restore(cpu, cs);
        return r;
    }
}

/* ======== 0x801870A4 ======== */

/* prim_xform3_task_run_b — sibling of prim_xform3_task_run (0x8018B100):
 * dual-buffer primitive-list transform + task runner (guest 0x801870A4,
 * 280B, 14 CPS blocks — all 14 addrs registered in clean_cps.map).
 * Same skeleton: saves caller s0-s6+ra to scratchpad 0x1F8003E0..0x3FC,
 * ctc2 ctrl29=1365 / ctrl30=1024 up front (the sibling has no ctrl setup),
 * walks `count` 0x28-byte records at a0. Per record with lh(rec+0xC)==0
 * and lw(rec)!=0 it calls 0x80186E64 (a1=prim+0x20) then 0x80186F5C
 * (a0=s4), loads V0.xy from rec+4/+8, runs GTE cmd 0x0480012, reads
 * MAC1-3 into gte_ctrl[5..7] (the sibling stashes them to SPAD instead),
 * computes a1 = s1 + lh(rec+0xE), then jalr's the record's 16-byte task
 * entries (count at [s2], entries at s2+4 stride 16: a3=ent[1],
 * a0=ent[2], a1=s1+lh, fn=ent[3]). Epilogue restores SPAD regs and
 * returns v0 = final record pointer (a0 + 0x28*count), or a0 when
 * count <= 0.
 *
 * ATOMIC clean port (was a 14-block CPS coroutine): the three guest
 * calls run synchronously through px_jal and every guest branch edge
 * stays a plain goto behind the same psx_check_interrupts_at resume
 * points — an IRQ taken at a check resumes through the generated block
 * at resume_pc, exactly like the CPS coroutine did. a4/a5 arrive on
 * the guest stack (sp+16/sp+20 -> s4/s5) exactly as generated reads
 * them. Disasm generated/SLES_017.22_full_40.c br2eu_func_801870A4. */
uint32_t prim_xform3_task_run_b(void)
{
  CPUState *cpu = clean_cpu_state();
  uint32_t pc;
  if (!cpu) return 0;
  pc = cpu->pc;
  if (pc != 0u && pc != 0x801870A4u) {
    switch (pc) {
    case 0x801870ACu: goto b0AC;
    case 0x801870F0u: goto b0F0;
    case 0x80187100u: goto b100;
    case 0x80187108u: goto b108;
    case 0x80187110u: goto b110;
    case 0x80187118u: goto b118;
    case 0x80187144u: goto b144;
    case 0x8018714Cu: goto b14C;
    case 0x80187164u: goto b164;
    case 0x80187178u: goto b178;
    case 0x80187180u: goto b180;
    case 0x8018718Cu: goto b18C;
    case 0x801871B4u: goto b1B4;
    default: break;
    }
  }

  /* block_801870A4 — entry: blez a3 -> shared epilogue; delay t0 = SPAD */
  { int _bc = ((int32_t)a3 <= 0);
    t0 = 0x1F800000u;                        /* delay: t0 = 0x1F800000 */
    if (_bc) {
      psx_check_interrupts_at(cpu, 0x801871B4u);
      goto b1B4;
    } else {
      psx_check_interrupts_at(cpu, 0x801870ACu);
      goto b0AC;
    } }

b0AC:
  /* save caller s0-s6 + ra into scratchpad 0x1F8003E0..0x3FC */
  br2_st32(t0 + 1020, ra);            /* ra  -> 0x1F8003FC */
  br2_st32(t0 + 1016, s0);            /* s0  -> 0x1F8003F8 */
  br2_st32(t0 + 1012, s1);            /* s1  -> 0x1F8003F4 */
  br2_st32(t0 + 1008, s2);            /* s2  -> 0x1F8003F0 */
  br2_st32(t0 + 1004, s3);            /* s3  -> 0x1F8003EC */
  br2_st32(t0 + 1000, s4);            /* s4  -> 0x1F8003E8 */
  br2_st32(t0 +  996, s5);            /* s5  -> 0x1F8003E4 */
  br2_st32(t0 +  992, s6);            /* s6  -> 0x1F8003E0 */
  t0  = 1365;
  gte_write_ctrl(cpu, 29, t0);                  /* ctc2 ctrl29 = 1365 */
  t0  = 1024;
  gte_write_ctrl(cpu, 30, t0);                  /* ctc2 ctrl30 = 1024 */
  s0 = a0;                            /* s0 = a0 */
  s1 = a1;                            /* s1 = a1 */
  s3 = a3;                            /* s3 = a3 */
  s4 = br2_ld32(sp + 16);            /* s4 = lw sp+16 (a4) */
  s5 = br2_ld32(sp + 20);            /* s5 = lw sp+20 (a5) */
  psx_check_interrupts_at(cpu, 0x801870F0u);
  goto b0F0;

b0F0:                                               /* record loop head */
  t0 = (uint32_t)(int32_t)(int16_t)br2_ld16(s0 + 12); /* lh sx16 */
  a1 = br2_ld32(s0);                  /* a1 = lw(s0) prim */
  { int _bc = (t0 != zero);              /* bne t0,zero -> skip */
    a0 = s5;                          /* delay: a0 = s5 */
    if (_bc) {
      psx_check_interrupts_at(cpu, 0x80187180u);
      goto b180;
    } else {
      psx_check_interrupts_at(cpu, 0x80187100u);
      goto b100;
    } }

b100:
  { int _bc = (a1 == zero);              /* beq a1,zero -> skip */
    /* nop delay slot */
    if (_bc) {
      psx_check_interrupts_at(cpu, 0x80187180u);
      goto b180;
    } else {
      psx_check_interrupts_at(cpu, 0x80187108u);
      goto b108;
    } }

b108:
  a1  = a1 + 32;                       /* delay: a1 = prim+0x20 */
  v0  = px_jal(cpu, 0x80186E64u, 0x80187110u);  /* jal -> 0x80186E64 */
  psx_check_interrupts_at(cpu, 0x80187110u);           /* return-addr boundary */
  goto b110;

b110:
  a0  = s4;                            /* delay: a0 = s4 */
  v0  = px_jal(cpu, 0x80186F5Cu, 0x80187118u);  /* jal -> 0x80186F5C */
  psx_check_interrupts_at(cpu, 0x80187118u);           /* return-addr boundary */
  goto b118;

b118:
  cpu->gte_data[0] = psx_cyc_lwc2_read(cpu, s0 + 4);    /* lwc2 gte[0] */
  gte_write_data(cpu, 1, psx_cyc_lwc2_read(cpu, s0 + 8)); /* lwc2 gte[1] */
  /* nop */
  gte_execute(cpu, 0x0480012u);                        /* GTE cmd 0x12 */
  s2 = br2_ld32(s0 + 28);             /* s2 = lw(s0+0x1C) tasks */
  /* nop */
  s6 = br2_ld32(s2);                  /* s6 = lw(s2) count */
  t2 = cpu->gte_data[27];                       /* mfc2 t2, data27 */
  t1  = cpu->gte_data[26];                       /* mfc2 t1, data26 */
  { int _bc = ((int32_t)t2 <= 0);            /* blez t2 -> skip rec */
    /* nop delay slot */
    if (_bc) {
      psx_check_interrupts_at(cpu, 0x80187180u);
      goto b180;
    } else {
      psx_check_interrupts_at(cpu, 0x80187144u);
      goto b144;
    } }

b144:
  { int _bc = (s6 == zero);              /* beq s6,zero -> skip */
    s2 = s2 + 4;                      /* delay: s2 += 4 */
    if (_bc) {
      psx_check_interrupts_at(cpu, 0x80187180u);
      goto b180;
    } else {
      psx_check_interrupts_at(cpu, 0x8018714Cu);
      goto b14C;
    } }

b14C:
  t0  = cpu->gte_data[25];                       /* mfc2 t0, data25 */
  t3 = (uint32_t)(int32_t)(int16_t)br2_ld16(s0 + 14); /* lh sx16 */
  cpu->gte_ctrl[5] = t0;                         /* ctc2 ctrl5 = MAC1 */
  cpu->gte_ctrl[6] = t1;                         /* ctc2 ctrl6 = MAC2 */
  cpu->gte_ctrl[7] = t2;                        /* ctc2 ctrl7 = MAC3 */
  a1  = s1 + t3;               /* a1 = s1 + lh(s0+0xE) */
  psx_check_interrupts_at(cpu, 0x80187164u);
  goto b164;

b164:                                               /* task-entry loop */
  a3 = br2_ld32(s2 + 4);               /* a3 = ent[1] */
  t0 = br2_ld32(s2 + 12);              /* t0 = ent[3] fn */
  a0 = br2_ld32(s2 + 8);               /* a0 = ent[2] */
  s6 = s6 + 0xFFFFFFFFu;              /* delay: s6-- */
  v0 = px_jal(cpu, t0, 0x80187178u);      /* jalr $ra,$t0 */
  psx_check_interrupts_at(cpu, 0x80187178u);           /* return-addr boundary */
  goto b178;

b178:
  { int _bc = ((int32_t)s6 > 0);              /* bgtz s6 -> next entry */
    s2 = s2 + 16;                     /* delay: s2 += 16 */
    if (_bc) {
      psx_check_interrupts_at(cpu, 0x80187164u);
      goto b164;
    } else {
      psx_check_interrupts_at(cpu, 0x80187180u);
      goto b180;
    } }

b180:                                               /* record loop tail */
  s3 = s3 + 0xFFFFFFFFu;              /* s3-- */
  { int _bc = ((int32_t)s3 > 0);              /* bgtz s3 -> next record */
    s0 = s0 + 40;                     /* delay: s0 += 0x28 */
    if (_bc) {
      psx_check_interrupts_at(cpu, 0x801870F0u);
      goto b0F0;
    } else {
      psx_check_interrupts_at(cpu, 0x8018718Cu);
      goto b18C;
    } }

b18C:                                               /* epilogue: restore SPAD */
  a0  = s0;                            /* a0 = final record ptr */
  t0  = 0x1F800000u;                           /* t0 = 0x1F800000 */
  ra = br2_ld32(t0 + 1020);            /* ra  <- 0x1F8003FC */
  s0 = br2_ld32(t0 + 1016);            /* s0  <- 0x1F8003F8 */
  s1 = br2_ld32(t0 + 1012);            /* s1  <- 0x1F8003F4 */
  s2 = br2_ld32(t0 + 1008);            /* s2  <- 0x1F8003F0 */
  s3 = br2_ld32(t0 + 1004);            /* s3  <- 0x1F8003EC */
  s4 = br2_ld32(t0 + 1000);            /* s4  <- 0x1F8003E8 */
  s5 = br2_ld32(t0 +  996);            /* s5  <- 0x1F8003E4 */
  s6 = br2_ld32(t0 +  992);            /* s6  <- 0x1F8003E0 */
  psx_check_interrupts_at(cpu, 0x801871B4u);
  goto b1B4;

b1B4:
  { uint32_t _jt = ra;                        /* jr $ra */
    v0 = a0;                            /* delay: v0 = a0 */
    psx_check_interrupts_at(cpu, _jt);
    cpu->pc = _jt;
    return v0; }
}

/* ======== 0x80188200 ======== */

/* prim_quad_emit_54 — quad GTE emitter over vertex-pointer records,
 * input stride 84 (0x54). a0 = record cursor (returned in v0), a1 = OT
 * base, a2 = out-delta select (0 -> t4=28, else 28+28=56), a3 = signed
 * count (<=0 -> return cursor unchanged).
 *
 * Per record: t6/t7/t8 = three vertex pointers at a0+0/+4/+8; their xyz
 * words load raw into GTE V0/V1/V2 (mtc2 data 12/13/14) and are stored
 * raw at out+8/+16/+24; NCLIP writes the MAC0-class flag into data[24];
 * MAC0<=0 skips the transform body. Otherwise: v1 attr record ptr =
 * ld32(a0+24), its *ptr word and lhu(ptr+4) split into (x&0xffff,
 * x>>16) -> mtc2 data9/10 with lwc2 data11 = ptr+4, lwc2 data17 =
 * t6+4, gte[6] attr word @a0+12, RTPS, lwc2 data18 = t7+4, lagged
 * swc2 gte[22]->out+4; the same mtc2 9/10/11 triple repeats verbatim
 * for vertices 2 and 3 (guest reloads the unchanged regs), each with
 * its own gte[6] attr word @a0+16/+20 and gte[19] = t8+4 before the
 * third RTPS; OP 0x158002D runs between vertex 2 and 3; final vertex
 * reads OTZ (data7), RTPS, then the indexed OT link
 * (slot = a1 + (otz & 0x1ffc), swl pair) and swc2 gte[22]->out+20.
 * a0 += 84 per element.
 * Disasm generated/SLES_017.22_full_40.c br2eu_func_80188200. */
uint32_t prim_quad_emit_54(uint32_t h0, uint32_t h1, uint32_t h2, uint32_t h3)
{
  CPUState *cpu = clean_cpu_state();
  (void)h0; (void)h1; (void)h2; (void)h3;

block_80188200:
  if ((int32_t)a3 <= 0) goto block_80188300;   /* blez a3 */

block_80188208:
  { int _bc = (a2 == zero);            /* beq a2,zero */
    t4 = 28;                               /* delay slot: t4=28 */
    if (_bc) goto block_80188214; else goto block_80188210; }

block_80188210:
  t4 = t4 + 28;                   /* t4 = 56 */
  /* fall through */

block_80188214:
  t6 = br2_ld32(a0);               /* t6 = vertex ptr0 */
  t7 = br2_ld32(a0 + 4);           /* t7 = vertex ptr1 */
  t8 = br2_ld32(a0 + 8);           /* t8 = vertex ptr2 */
  t0  = br2_ld32(t6);              /* t0 = *t6 (xyz) */
  t1  = br2_ld32(t7);              /* t1 = *t7 */
  t2 = br2_ld32(t8);              /* t2 = *t8 */
  gte_write_data(cpu, 12, t0);               /* mtc2 V0.xy */
  gte_write_data(cpu, 13, t1);               /* mtc2 V0.z  */
  gte_write_data(cpu, 14, t2);              /* mtc2        */
  a3  = a3 + 0xFFFFFFFFu;           /* a3-- */
  t3 = a0 + t4;          /* t3 = a0+t4 (out) */
  gte_execute(cpu, 0x1400006u);                       /* NCLIP */
  br2_st32(t3 + 8,  t0);
  br2_st32(t3 + 16, t1);
  br2_st32(t3 + 24, t2);
  t5 = cpu->gte_data[24];                   /* mfc2 t5, data24 */
  if ((int32_t)t5 <= 0) goto block_801882F8;/* blez t5 */

block_80188260:
  t0  = br2_ld32(a0 + 24);          /* v1 attr ptr */
  cpu->gte_data[6] = psx_cyc_lwc2_read(cpu, a0 + 12); /* lwc2 gte[6] */
  t1  = br2_ld32(t0);               /* *attrptr */
  t2 = br2_ld16(t0 + 4);           /* lhu attrptr+4 */
  t0  = t1 << 16;
  t0  = (uint32_t)t0 >> 16;         /* *ptr low16 */
  t1  = (uint32_t)t1 >> 16;         /* *ptr high16 */
  gte_write_data(cpu, 9,  t0);               /* mtc2 */
  gte_write_data(cpu, 10, t1);               /* mtc2 */
  gte_write_data(cpu, 11, t2);              /* mtc2 */
  gte_write_data(cpu, 17, psx_cyc_lwc2_read(cpu, t6 + 4)); /* lwc2 */
  gte_execute(cpu, 0x138041Cu);                       /* RTPS */
  gte_write_data(cpu, 18, psx_cyc_lwc2_read(cpu, t7 + 4)); /* lwc2 */
  br2_st32(t3 + 4, cpu->gte_data[22]);      /* swc2 gte[22] */
  gte_precision_store_word(t3 + 4, 22);
  gte_write_data(cpu, 9,  t0);               /* mtc2 (repeat) */
  gte_write_data(cpu, 10, t1);               /* mtc2 (repeat) */
  gte_write_data(cpu, 11, t2);              /* mtc2 (repeat) */
  cpu->gte_data[6] = psx_cyc_lwc2_read(cpu, a0 + 16); /* lwc2 gte[6] */
  gte_execute(cpu, 0x138041Cu);                       /* RTPS */
  gte_write_data(cpu, 19, psx_cyc_lwc2_read(cpu, t8 + 4)); /* lwc2 */
  gte_execute(cpu, 0x158002Du);                       /* OP */
  br2_st32(t3 + 12, cpu->gte_data[22]);     /* swc2 gte[22] */
  gte_precision_store_word(t3 + 12, 22);
  gte_write_data(cpu, 9,  t0);               /* mtc2 (repeat) */
  gte_write_data(cpu, 10, t1);               /* mtc2 (repeat) */
  gte_write_data(cpu, 11, t2);              /* mtc2 (repeat) */
  cpu->gte_data[6] = psx_cyc_lwc2_read(cpu, a0 + 20); /* lwc2 gte[6] */
  t0  = gte_read_data(cpu, 7);               /* mfc2 t0, OTZ */
  gte_execute(cpu, 0x138041Cu);                       /* RTPS */
  v0  = t0 & 0x1FFCu;               /* otz & 0x1ffc */
  v0  = a1 + v0;           /* OT slot */
  t0  = br2_ld32(v0);               /* old = *slot */
  t1  = t3 << 8;                   /* out << 8 */
  swl_guest(v0 + 2, t1);            /* swl slot+2 */
  t0  = t0 << 8;                    /* old << 8 */
  swl_guest(t3 + 2, t0);           /* swl out+2 */
  br2_st32(t3 + 20, cpu->gte_data[22]);     /* swc2 gte[22] */
  gte_precision_store_word(t3 + 20, 22);
  /* fall through */

block_801882F8:
  { int _bc = ((int32_t)a3 > 0);             /* bgtz a3 */
    a0 = a0 + 84;                   /* delay slot: a0 += 0x54 */
    if (_bc) goto block_80188214; else goto block_80188300; }

block_80188300:
  v0 = a0;                          /* move v0,a0 */
  return v0;
}

/* ======== 0x80188308 ======== */

/* prim_quad_emit_5c — quad GTE emitter over vertex-pointer records,
 * input stride 92 (0x5c). Same prologue/NCLIP/raw-store skeleton as
 * prim_quad_emit_54 but out-delta t4 = 36 (a2==0) else 36+28=64, and a
 * DIFFERENT vertex-1 body: each vertex gets its own attr record ptr
 * (ld32 a0+24/+28/+32), lwc2 gte[17/18/19] = t6/t7/t8+4 interleaved
 * BEFORE that vertex's attr word, gte[6] attr words @a0+12/+16/+20,
 * lwc2 gte[11] = attrptr+4, and the lagged swc2 gte[22] -> out+4/+12
 * lands inside the NEXT vertex's section. OP 0x158002D runs inside
 * vertex 3's section (after its swc2, before the attr split). Final
 * vertex reads OTZ (data7), RTPS, indexed OT link, swc2 gte[22]->out+20.
 * a0 += 92 per element.
 * Disasm generated/SLES_017.22_full_40.c br2eu_func_80188308. */
uint32_t prim_quad_emit_5c(uint32_t h0, uint32_t h1, uint32_t h2, uint32_t h3)
{
  CPUState *cpu = clean_cpu_state();
  (void)h0; (void)h1; (void)h2; (void)h3;

block_80188308:
  if ((int32_t)a3 <= 0) goto block_8018842C;   /* blez a3 */

block_80188310:
  { int _bc = (a2 == zero);            /* beq a2,zero */
    t4 = 36;                               /* delay slot: t4=36 */
    if (_bc) goto block_8018831C; else goto block_80188318; }

block_80188318:
  t4 = t4 + 28;                   /* t4 = 64 */
  /* fall through */

block_8018831C:
  t6 = br2_ld32(a0);               /* t6 = vertex ptr0 */
  t7 = br2_ld32(a0 + 4);           /* t7 = vertex ptr1 */
  t8 = br2_ld32(a0 + 8);           /* t8 = vertex ptr2 */
  t0  = br2_ld32(t6);              /* t0 = *t6 (xyz) */
  t1  = br2_ld32(t7);              /* t1 = *t7 */
  t2 = br2_ld32(t8);              /* t2 = *t8 */
  gte_write_data(cpu, 12, t0);               /* mtc2 V0.xy */
  gte_write_data(cpu, 13, t1);               /* mtc2 V0.z  */
  gte_write_data(cpu, 14, t2);              /* mtc2        */
  a3  = a3 + 0xFFFFFFFFu;           /* a3-- */
  t3 = a0 + t4;          /* t3 = a0+t4 (out) */
  gte_execute(cpu, 0x1400006u);                       /* NCLIP */
  br2_st32(t3 + 8,  t0);
  br2_st32(t3 + 16, t1);
  br2_st32(t3 + 24, t2);
  t5 = cpu->gte_data[24];                   /* mfc2 t5, data24 */
  if ((int32_t)t5 <= 0) goto block_80188424;/* blez t5 */

block_80188368:
  t0  = br2_ld32(a0 + 24);          /* v1 attr ptr */
  gte_write_data(cpu, 17, psx_cyc_lwc2_read(cpu, t6 + 4)); /* lwc2 */
  t2 = br2_ld32(t0);               /* *attrptr */
  cpu->gte_data[6] = psx_cyc_lwc2_read(cpu, a0 + 12); /* lwc2 gte[6] */
  t1  = t2 << 16;
  t1  = (uint32_t)t1 >> 16;         /* *ptr low16 */
  t2 = (uint32_t)t2 >> 16;        /* *ptr high16 */
  gte_write_data(cpu, 9,  t1);               /* mtc2 */
  gte_write_data(cpu, 10, t2);              /* mtc2 */
  gte_write_data(cpu, 11, psx_cyc_lwc2_read(cpu, t0 + 4)); /* lwc2 */
  gte_execute(cpu, 0x138041Cu);                       /* RTPS (v1) */
  t0  = br2_ld32(a0 + 28);          /* v2 attr ptr */
  gte_write_data(cpu, 18, psx_cyc_lwc2_read(cpu, t7 + 4)); /* lwc2 */
  t2 = br2_ld32(t0);               /* *attrptr */
  br2_st32(t3 + 4, cpu->gte_data[22]);      /* swc2 gte[22] (v1) */
  gte_precision_store_word(t3 + 4, 22);
  t1  = t2 << 16;
  t1  = (uint32_t)t1 >> 16;
  t2 = (uint32_t)t2 >> 16;
  gte_write_data(cpu, 9,  t1);               /* mtc2 */
  gte_write_data(cpu, 10, t2);              /* mtc2 */
  gte_write_data(cpu, 11, psx_cyc_lwc2_read(cpu, t0 + 4)); /* lwc2 */
  cpu->gte_data[6] = psx_cyc_lwc2_read(cpu, a0 + 16); /* lwc2 gte[6] */
  gte_execute(cpu, 0x138041Cu);                       /* RTPS (v2) */
  t0  = br2_ld32(a0 + 32);          /* v3 attr ptr */
  gte_write_data(cpu, 19, psx_cyc_lwc2_read(cpu, t8 + 4)); /* lwc2 */
  t2 = br2_ld32(t0);               /* *attrptr */
  br2_st32(t3 + 12, cpu->gte_data[22]);     /* swc2 gte[22] (v2) */
  gte_precision_store_word(t3 + 12, 22);
  gte_execute(cpu, 0x158002Du);                       /* OP */
  t1  = t2 << 16;
  t1  = (uint32_t)t1 >> 16;
  t2 = (uint32_t)t2 >> 16;
  gte_write_data(cpu, 9,  t1);               /* mtc2 */
  gte_write_data(cpu, 10, t2);              /* mtc2 */
  gte_write_data(cpu, 11, psx_cyc_lwc2_read(cpu, t0 + 4)); /* lwc2 */
  cpu->gte_data[6] = psx_cyc_lwc2_read(cpu, a0 + 20); /* lwc2 gte[6] */
  t0  = gte_read_data(cpu, 7);               /* mfc2 t0, OTZ */
  gte_execute(cpu, 0x138041Cu);                       /* RTPS (v3) */
  v0  = t0 & 0x1FFCu;               /* otz & 0x1ffc */
  v0  = a1 + v0;           /* OT slot */
  t0  = br2_ld32(v0);               /* old = *slot */
  t1  = t3 << 8;                   /* out << 8 */
  swl_guest(v0 + 2, t1);            /* swl slot+2 */
  t0  = t0 << 8;                    /* old << 8 */
  swl_guest(t3 + 2, t0);           /* swl out+2 */
  br2_st32(t3 + 20, cpu->gte_data[22]);     /* swc2 gte[22] */
  gte_precision_store_word(t3 + 20, 22);
  /* fall through */

block_80188424:
  { int _bc = ((int32_t)a3 > 0);             /* bgtz a3 */
    a0 = a0 + 92;                   /* delay slot: a0 += 0x5c */
    if (_bc) goto block_8018831C; else goto block_8018842C; }

block_8018842C:
  v0 = a0;                          /* move v0,a0 */
  return v0;
}

/* ======== 0x80188434 ======== */

/* prim_emit_48 — single-vertex GTE emitter, input stride 72 (0x48).
 * a0 = record cursor (returned in v0), a1 = OT base, a2 = out-delta
 * select (0 -> t4=24, else 24+24=48), a3 = signed count.
 *
 * Per record: same three-pointer prologue as the quad family (t6/t7/t8
 * = ptrs at a0+0/+4/+8, xyz -> mtc2 12/13/14, raw xyz stores at
 * out+8/+12/+16 — packed stride 4, NCLIP, MAC0<=0 skips). Otherwise:
 * t9 = ld32(a0+12) companion ptr, t0 = ld32(a0+20) attr ptr,
 * t5 = *t9 stored raw at out+20, lwc2 gte[16/17/18] = t6/t7/t8+4 and
 * gte[19] = t9+4, AVSZ4 (0x168002E) BEFORE the attr split; *t0 splits
 * into mtc2 data9/10 with lwc2 data11 = t0+4, gte[6] attr word @a0+16,
 * OTZ (data7) read, RTPS, indexed OT link, swc2 gte[22]->out+4.
 * a0 += 72 per element.
 * Disasm generated/SLES_017.22_full_40.c br2eu_func_80188434. */
uint32_t prim_emit_48(uint32_t h0, uint32_t h1, uint32_t h2, uint32_t h3)
{
  CPUState *cpu = clean_cpu_state();
  (void)h0; (void)h1; (void)h2; (void)h3;

block_80188434:
  if ((int32_t)a3 <= 0) goto block_80188508;   /* blez a3 */

block_8018843C:
  { int _bc = (a2 == zero);            /* beq a2,zero */
    t4 = 24;                               /* delay slot: t4=24 */
    if (_bc) goto block_80188448; else goto block_80188444; }

block_80188444:
  t4 = t4 + 24;                   /* t4 = 48 */
  /* fall through */

block_80188448:
  t6 = br2_ld32(a0);               /* t6 = vertex ptr0 */
  t7 = br2_ld32(a0 + 4);           /* t7 = vertex ptr1 */
  t8 = br2_ld32(a0 + 8);           /* t8 = vertex ptr2 */
  t0  = br2_ld32(t6);              /* t0 = *t6 (xyz) */
  t1  = br2_ld32(t7);              /* t1 = *t7 */
  t2 = br2_ld32(t8);              /* t2 = *t8 */
  gte_write_data(cpu, 12, t0);               /* mtc2 V0.xy */
  gte_write_data(cpu, 13, t1);               /* mtc2 V0.z  */
  gte_write_data(cpu, 14, t2);              /* mtc2        */
  a3  = a3 + 0xFFFFFFFFu;           /* a3-- */
  t3 = a0 + t4;          /* t3 = a0+t4 (out) */
  gte_execute(cpu, 0x1400006u);                       /* NCLIP */
  br2_st32(t3 + 8,  t0);
  br2_st32(t3 + 12, t1);
  br2_st32(t3 + 16, t2);
  t5 = cpu->gte_data[24];                   /* mfc2 t5, data24 */
  if ((int32_t)t5 <= 0) goto block_80188500;/* blez t5 */

block_80188494:
  t9 = br2_ld32(a0 + 12);          /* t9 = *(a0+12) ptr */
  t0  = br2_ld32(a0 + 20);          /* t0 = *(a0+20) ptr */
  t5 = br2_ld32(t9);              /* t5 = *t9 */
  gte_write_data(cpu, 16, psx_cyc_lwc2_read(cpu, t6 + 4)); /* lwc2 */
  gte_write_data(cpu, 17, psx_cyc_lwc2_read(cpu, t7 + 4)); /* lwc2 */
  gte_write_data(cpu, 18, psx_cyc_lwc2_read(cpu, t8 + 4)); /* lwc2 */
  gte_write_data(cpu, 19, psx_cyc_lwc2_read(cpu, t9 + 4)); /* lwc2 */
  br2_st32(t3 + 20, t5);          /* sw t5,20(t3) */
  gte_execute(cpu, 0x168002Eu);                       /* AVSZ4 */
  t2 = br2_ld32(t0);               /* *t0 */
  cpu->gte_data[6] = psx_cyc_lwc2_read(cpu, a0 + 16); /* lwc2 gte[6] */
  t1  = t2 << 16;
  t1  = (uint32_t)t1 >> 16;         /* *t0 low16 */
  t2 = (uint32_t)t2 >> 16;        /* *t0 high16 */
  gte_write_data(cpu, 9,  t1);               /* mtc2 */
  gte_write_data(cpu, 10, t2);              /* mtc2 */
  gte_write_data(cpu, 11, psx_cyc_lwc2_read(cpu, t0 + 4)); /* lwc2 */
  t0  = gte_read_data(cpu, 7);               /* mfc2 t0, OTZ */
  gte_execute(cpu, 0x138041Cu);                       /* RTPS */
  v0  = t0 & 0x1FFCu;               /* otz & 0x1ffc */
  v0  = a1 + v0;           /* OT slot */
  t0  = br2_ld32(v0);               /* old = *slot */
  t1  = t3 << 8;                   /* out << 8 */
  swl_guest(v0 + 2, t1);            /* swl slot+2 */
  t0  = t0 << 8;                    /* old << 8 */
  swl_guest(t3 + 2, t0);           /* swl out+2 */
  br2_st32(t3 + 4, cpu->gte_data[22]);      /* swc2 gte[22] */
  gte_precision_store_word(t3 + 4, 22);
  /* fall through */

block_80188500:
  { int _bc = ((int32_t)a3 > 0);             /* bgtz a3 */
    a0 = a0 + 72;                   /* delay slot: a0 += 0x48 */
    if (_bc) goto block_80188448; else goto block_80188508; }

block_80188508:
  v0 = a0;                          /* move v0,a0 */
  return v0;
}

/* ======== 0x801890DC ======== */

/* prim_persp_emit_78 — perspective GTE emitter, input stride 120
 * (0x78). a0 = record cursor (returned in v0), a1 = OT base, a2 =
 * out-delta select (0 -> t4=40, else 40+40=80), a3 = signed count.
 *
 * Per record: six packed vertex words lwc2 into GTE V0/V1/V2 (regs
 * 0-5, alternating raw gte_data[]/gte_write_data forms exactly as
 * generated); RTPT (0x0280030); t3 = a0+t4; attribute byte =
 * lbu(out+7)<<24 | 0x00808080 written DIRECT to gte_data[6]; companion
 * words t1 = ld32(a0+24), t2 = ld32(a0+28); cfc2 ctrl31 read (dead —
 * result unused, faithful); NCLIP; mtc2 gte[0] = t1 raw, gte[1] = t2
 * via gte_write_data; MAC0<=0 skips. Otherwise: gte cmd 0x0180001,
 * second pair t1 = ld32(a0+32), t2 = ld32(a0+36) -> gte[0]/[1],
 * swc2 gte[14]->out+32, sw SXY0 (data12 saved in t9) -> out+8,
 * gte cmd 0x108041B, FIXED OT link at a1 (lw a1, swl pair), swc2
 * gte[12]->out+16, swc2 gte[13]->out+24, swc2 gte[22]->out+4.
 * a0 += 120 per element.
 * Disasm generated/SLES_017.22_full_40.c br2eu_func_801890DC. */
uint32_t prim_persp_emit_78(uint32_t h0, uint32_t h1, uint32_t h2, uint32_t h3)
{
  CPUState *cpu = clean_cpu_state();
  (void)h0; (void)h1; (void)h2; (void)h3;

block_801890DC:
  if ((int32_t)a3 <= 0) goto block_8018919C;   /* blez a3 */

block_801890E4:
  { int _bc = (a2 == zero);            /* beq a2,zero */
    t4 = 40;                               /* delay slot: t4=40 */
    if (_bc) goto block_801890F0; else goto block_801890EC; }

block_801890EC:
  t4 = t4 + 40;                   /* t4 = 80 */
  /* fall through */

block_801890F0:
  cpu->gte_data[0] = psx_cyc_lwc2_read(cpu, a0);           /* lwc2 gte[0] */
  gte_write_data(cpu, 1, psx_cyc_lwc2_read(cpu, a0 + 4));  /* lwc2 gte[1] */
  cpu->gte_data[2] = psx_cyc_lwc2_read(cpu, a0 + 8);       /* lwc2 gte[2] */
  gte_write_data(cpu, 3, psx_cyc_lwc2_read(cpu, a0 + 12)); /* lwc2 gte[3] */
  cpu->gte_data[4] = psx_cyc_lwc2_read(cpu, a0 + 16);      /* lwc2 gte[4] */
  gte_write_data(cpu, 5, psx_cyc_lwc2_read(cpu, a0 + 20)); /* lwc2 gte[5] */
  a3  = a3 + 0xFFFFFFFFu;           /* a3-- */
  gte_execute(cpu, 0x0280030u);                       /* RTPT */
  t3 = a0 + t4;          /* t3 = a0+t4 (out) */
  t8 = br2_ld8(t3 + 7);           /* lbu t8,7(t3) attr */
  t9 = 0x0080u << 16;                       /* lui t9,0x80 */
  t9 = t9 | 0x8080u;              /* ori t9,0x8080 */
  t8 = t8 << 24;                  /* attr << 24 */
  t8 = t8 | t9;         /* | 0x00808080 */
  t1  = br2_ld32(a0 + 24);          /* t1 = *(a0+24) */
  t2 = br2_ld32(a0 + 28);          /* t2 = *(a0+28) */
  v0  = gte_read_ctrl(cpu, 31);              /* cfc2 v0,ctrl31 */
  gte_execute(cpu, 0x1400006u);                       /* NCLIP */
  cpu->gte_data[6] = t8;                    /* mtc2 gte[6] attr */
  cpu->gte_data[0] = t1;                     /* mtc2 gte[0] */
  gte_write_data(cpu, 1, t2);               /* mtc2 gte[1] */
  t0  = cpu->gte_data[24];                   /* mfc2 t0, data24 */
  t9 = cpu->gte_data[12];                   /* mfc2 t9, SXY0 */
  if ((int32_t)t0 <= 0) goto block_80189194; /* blez t0 */

block_80189154:
  gte_execute(cpu, 0x0180001u);                       /* gte cmd 0x01 */
  t1  = br2_ld32(a0 + 32);          /* t1 = *(a0+32) */
  t2 = br2_ld32(a0 + 36);          /* t2 = *(a0+36) */
  br2_st32(t3 + 32, cpu->gte_data[14]);     /* swc2 gte[14] */
  gte_precision_store_word(t3 + 32, 14);
  cpu->gte_data[0] = t1;                     /* mtc2 gte[0] */
  gte_write_data(cpu, 1, t2);               /* mtc2 gte[1] */
  br2_st32(t3 + 8, t9);           /* sw t9,SXY0 -> out+8 */
  gte_execute(cpu, 0x108041Bu);                       /* gte cmd 0x1B */
  t0  = br2_ld32(a1);               /* old = *a1 (OT) */
  br2_st32(t3 + 16, cpu->gte_data[12]);     /* swc2 gte[12] */
  gte_precision_store_word(t3 + 16, 12);
  br2_st32(t3 + 24, cpu->gte_data[13]);     /* swc2 gte[13] */
  gte_precision_store_word(t3 + 24, 13);
  t1  = t3 << 8;                   /* out << 8 */
  swl_guest(a1 + 2, t1);            /* swl a1+2 */
  t0  = t0 << 8;                    /* old << 8 */
  swl_guest(t3 + 2, t0);           /* swl out+2 */
  br2_st32(t3 + 4, cpu->gte_data[22]);      /* swc2 gte[22] */
  gte_precision_store_word(t3 + 4, 22);
  /* fall through */

block_80189194:
  { int _bc = ((int32_t)a3 > 0);             /* bgtz a3 */
    a0 = a0 + 120;                  /* delay slot: a0 += 0x78 */
    if (_bc) goto block_801890F0; else goto block_8018919C; }

block_8018919C:
  v0 = a0;                          /* move v0,a0 */
  return v0;
}

/* ======== 0x8018B738 ======== */

/* prim_persp_ot_emit_var — parameterized prologue of the
 * prim_persp_ot_emit family (guest 0x8018B738, 52B, 5 CPS blocks).
 * The 0x8018B748 alternate entry (t6/t7/t8 = 40/112/8) shares the same
 * body via prim_persp_ot_emit_var_entry. This file covers
 * the 0x8018B738 entry (t6/t7/t8 = 24/80/4):
 *   a3 <= 0  -> tail to 0x8018B88C epilogue (v0 = a0)
 *   a2 == 0  -> tail to 0x8018B76C with t4 = 32
 *   a2 != 0  -> t4 = 32 + t6 = 56, tail to 0x8018B76C
 * The callee consumes the live cursor/OT/count/delta/strides from
 * gpr[4]/[5]/[7]/[12]/[15]/[24] exactly like the generated fallthrough.
 * Disasm generated/SLES_017.22_full_41.c br2eu_func_8018B738. */
static uint32_t prim_persp_ot_emit_var_entry(uint32_t x6, uint32_t x7, uint32_t x8)
{
  CPUState *cpu = clean_cpu_state();

  t6 = x6;
  t7 = x7;
  t8 = x8;
  if ((int32_t)a3 <= 0) {                  /* blez a3 -> 0x8018B88C */
    v0 = a0;                      /* v0 = a0 */
    return v0;
  }
  t4 = 32;                                /* delay slot: t4 = 32 */
  if (a2 != zero)                   /* bnez a2 -> B768 */
    t4 = t4 + t6;     /* t4 += t6 */
  /* CPS fallthrough into 0x8018B76C — direct clean call on live regs. */
  return prim_persp_ot_emit(a0, a1, a3,
                            t4, t7, t8);
}

uint32_t prim_persp_ot_emit_var(uint32_t h0, uint32_t h1, uint32_t h2, uint32_t h3)
{
  (void)h0; (void)h1; (void)h2; (void)h3;
  return prim_persp_ot_emit_var_entry(24, 80, 4);   /* 0x8018b738 */
}

uint32_t prim_persp_ot_emit_var_112(uint32_t h0, uint32_t h1, uint32_t h2, uint32_t h3)
{
  (void)h0; (void)h1; (void)h2; (void)h3;
  return prim_persp_ot_emit_var_entry(40, 112, 8);  /* 0x8018b748 */
}

/* ======== 0x8018B88C ======== */

/* prim_emit_ret_a0 — shared `move v0,a0; jr ra` epilogue piece of the
 * prim_persp_ot_emit family (guest 0x8018B88C, 8B). Reached by CPS
 * tail-dispatch from the family prologues when count <= 0.
 * Disasm generated/SLES_017.22_full_41.c br2eu_func_8018B88C. */
uint32_t prim_emit_ret_a0(void)
{
  CPUState *cpu = clean_cpu_state();
  v0 = a0;                        /* delay slot: v0 = a0 */
  return v0;
}

/* ======== 0x8018B894 ======== */

/* prim_persp_ot_emit_58 — perspective OT emitter, input stride 88
 * (0x58 = guest t7), out-stride 8 (guest t8), out-delta t4 = 24
 * (a2==0) else 24+32=56 (guest t6=32). a0 = record cursor (returned in
 * v0), a1 = OT base, a2 = delta select, a3 = signed count.
 *
 * Per record: six packed vertex words lwc2 into GTE V0/V1/V2 (regs
 * 0-5, alternating raw gte_data[]/gte_write_data forms); RTPT
 * (0x0280030); NCLIP; t9 = cfc2-ctrl31 & 0x7FC40000 — nonzero skips the
 * record entirely (no stores). Otherwise t3 = a0+t4+8; MAC0<=0 exits;
 * SXY0..2 screen-cull accumulate (sx via psx_ws_cull_sltiu on the low
 * halves, sy via arith>>16 < 480), SXY0 stored at out+8 in the sy-branch
 * DELAY SLOT (unconditional once past the MAC0 gate); on pass,
 * SXY1/SXY2 store at out+16/+24 via t3 += t8 steps, t3 recomputed to
 * base, FIXED OT link at a1 (lw a1, swl pair). a0 += 88 per element.
 * Disasm generated/SLES_017.22_full_41.c br2eu_func_8018B894. */
uint32_t prim_persp_ot_emit_58(uint32_t h0, uint32_t h1, uint32_t h2, uint32_t h3)
{
  CPUState *cpu = clean_cpu_state();
  (void)h0; (void)h1; (void)h2; (void)h3;

block_8018B894:
  t6 = 32;                                /* t6 = 32 */
  t7 = 88;                                /* t7 = 88 */
  t8 = 8;                                 /* t8 = 8  */
  /* fall into blez a3 */

block_8018B8A0:
  if ((int32_t)a3 <= 0) goto block_8018B984;/* blez a3 */

block_8018B8A8:
  { int _bc = (a2 == zero);            /* beq a2,zero */
    t4 = 24;                               /* delay slot: t4=24 */
    if (_bc) goto block_8018B8B4; else goto block_8018B8B0; }

block_8018B8B0:
  t4 = t4 + t6;       /* t4 += t6 (56) */
  /* fall through */

block_8018B8B4:                                     /* record loop head */
  cpu->gte_data[0] = psx_cyc_lwc2_read(cpu, a0);           /* lwc2 gte[0] */
  gte_write_data(cpu, 1, psx_cyc_lwc2_read(cpu, a0 + 4));  /* lwc2 gte[1] */
  cpu->gte_data[2] = psx_cyc_lwc2_read(cpu, a0 + 8);       /* lwc2 gte[2] */
  gte_write_data(cpu, 3, psx_cyc_lwc2_read(cpu, a0 + 12)); /* lwc2 gte[3] */
  cpu->gte_data[4] = psx_cyc_lwc2_read(cpu, a0 + 16);      /* lwc2 gte[4] */
  gte_write_data(cpu, 5, psx_cyc_lwc2_read(cpu, a0 + 20)); /* lwc2 gte[5] */
  a3  = a3 + 0xFFFFFFFFu;           /* a3-- */
  gte_execute(cpu, 0x0280030u);                       /* RTPT */
  t9 = 0x7FC4u << 16;                       /* t9 = 0x7FC40000 */
  v0  = gte_read_ctrl(cpu, 31);              /* cfc2 v0,ctrl31 */
  gte_execute(cpu, 0x1400006u);                       /* NCLIP */
  /* nop */
  t9 = v0 & t9;          /* t9 = flag & mask */
  { int _bc = (t9 != zero);          /* bne t9,zero -> skip */
    t3 = a0 + t4;        /* delay: t3 = a0+t4 */
    if (_bc) goto block_8018B984; else goto block_8018B8F0; }

block_8018B8F0:
  t3 = t3 + 8;                    /* t3 += 8 (out) */
  t1  = cpu->gte_data[24];                   /* mfc2 t1, MAC0 */
  t0  = cpu->gte_data[12];                   /* mfc2 t0, SXY0 */
  t9 = t0 & 0xFFFFu;               /* delay: t9 = sxy0 lo */
  if ((int32_t)t1 <= 0) goto block_8018B984; /* blez t1 */

block_8018B904:
  t1  = cpu->gte_data[13];                   /* mfc2 t1, SXY1 */
  t2 = cpu->gte_data[14];                   /* mfc2 t2, SXY2 */
  t9 = psx_ws_cull_sltiu(t9, 512); /* sx cull sxy0 */
  t5 = t1 & 0xFFFFu;
  t5 = psx_ws_cull_sltiu(t5, 512); /* sx cull sxy1 */
  t9 = t9 + t5;
  t5 = t2 & 0xFFFFu;
  t5 = psx_ws_cull_sltiu(t5, 512); /* sx cull sxy2 */
  t9 = t9 + t5;
  { int _bc = (t9 == zero);          /* beq sx_ok,zero */
    t9 = (uint32_t)((int32_t)t0 >> 16); /* delay: sxy0 hi */
    if (_bc) goto block_8018B97C; else goto block_8018B930; }

block_8018B930:
  t9 = (t9 < (uint32_t)480) ? 1u : 0u;  /* sltiu t9,480 */
  t5 = (uint32_t)((int32_t)t1 >> 16);
  t5 = (t5 < (uint32_t)480) ? 1u : 0u;
  t9 = t9 + t5;
  t5 = (uint32_t)((int32_t)t2 >> 16);
  t5 = (t5 < (uint32_t)480) ? 1u : 0u;
  t9 = t9 + t5;
  { int _bc = (t9 == zero);          /* beq sy_ok,zero */
    br2_st32(t3, t0);              /* delay: sw SXY0,(t3) */
    if (_bc) goto block_8018B97C; else goto block_8018B954; }

block_8018B954:
  t3 = t3 + t8;        /* t3 += t8 */
  br2_st32(t3, t1);               /* sw SXY1,(t3) */
  t3 = t3 + t8;        /* t3 += t8 */
  br2_st32(t3, t2);              /* sw SXY2,(t3) */
  t3 = a0 + t4;         /* t3 = a0+t4 (base) */
  t0  = br2_ld32(a1);              /* old = *a1 (OT) */
  t1  = t3 << 8;                  /* out << 8 */
  swl_guest(a1 + 2, t1);           /* swl a1+2 */
  t0  = t0 << 8;                   /* old << 8 */
  swl_guest(t3 + 2, t0);          /* swl out+2 */
  /* fall through */

block_8018B97C:
  { int _bc = ((int32_t)a3 > 0);            /* bgtz a3 */
    a0 = a0 + t7;        /* delay: a0 += t7 (88) */
    if (_bc) goto block_8018B8B4; else goto block_8018B984; }

block_8018B984:
  v0 = a0;                         /* delay: v0 = a0 */
  return v0;
}

/* ======== 0x8018BAE8 ======== */

/* prim_emit_ret_v0 — bare `nop; jr ra` piece (guest 0x8018BAE8, 8B):
 * returns v0 unchanged. Sibling epilogue piece of the emit family.
 * Disasm generated/SLES_017.22_full_41.c br2eu_func_8018BAE8. */
uint32_t prim_emit_ret_v0(void)
{
  CPUState *cpu = clean_cpu_state();
  return v0;
}
