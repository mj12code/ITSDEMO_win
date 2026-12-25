#define _CRT_SECURE_NO_WARNINGS
#include "runtime.h"
#include "calls.h"
#include "platform.h"

#include <cstdio>
#include <cstdarg>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

/* TEMP: symbolized native backtrace for the write watchpoint. */
#include <windows.h>
#include <tlhelp32.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

Cpu cpu = {};
uint16_t tmp = 0;
uint16_t tmp2 = 0;
uint32_t tmp32 = 0;
uint8_t arena[0x110000];
uint8_t g_port_map[0x10000];   /* ISA port write echo (see runtime.h) */
uint32_t g_port_tick;          /* drives the VGA retrace / attribute status bits */
bool g_temp_enter_trace = false; /* TEMP */
int g_temp_br_trace = 0; /* TEMP */
int g_temp_stage_entered = 0; /* TEMP */
uint8_t *g_temp_watch = nullptr; /* TEMP */
int g_temp_watch_len = 2;        /* TEMP */
/* TEMP: permanent watch on the WALL_320 F70 ramp base/count pair (module DS:0x2DF4
   == EXE DATA 0x68D4 through the 6A50 alias). Armed from the first instruction and
   never re-armed, so neither SetSeg's own watch nor a dispatch boundary can blind it. */
uint8_t *g_temp_watch2 = nullptr;
int g_temp_watch2_len = 0xC0;    /* TEMP */
/* TEMP: third slot, armed by the .32 module loader on the module's own data-selector
   header word (image+0xC4 for VRVECLIN). Nothing else re-arms it. */
uint8_t *g_temp_watch3 = nullptr;
int g_temp_watch3_len = 0;
/* TEMP: the Ray floor tile/page-selector table window. */
uint8_t *g_temp_watch4 = nullptr;
int g_temp_watch4_len = 0;
/* TEMP: read the env flag at static-init time so the heap allocator (which has no
   env access of its own) can arm the watch when the table block is allocated. */
int g_temp_watch4_arm = 0;
static struct TblWatchArm {
    TblWatchArm() { if (std::getenv("ITSDEMO_TBLWATCH")) g_temp_watch4_arm = 1; }
} g_tbl_watch_arm;
/* TEMP: the Ray per-row chain-head table (EXE DATA 0x5600). */
uint8_t *g_temp_watch5 = reinterpret_cast<uint8_t *>(&g) + 0x5600;
int g_temp_watch5_len = 0x9A4;
/* TEMP: sixth slot: the VRFLR320 module DS word at +0x74, the sine-table index the
   ray renderers read (`mov bx,[0x74]` then `es:[bx*2]` with es=AB18). Every ray
   renderer reads it; no lifted code writes it, so it stays 0, the sine word is 0,
   the U texture step ([0x2FCC]) is 0 and the floor span never advances in U.
   Armed on the module block at registration (ITSDEMO_SINWATCH=1). */
uint8_t *g_temp_watch6 = nullptr;
int g_temp_watch6_len = 0;
/* TEMP: eighth slot: WALL_320 plane-record block page (armed by 14A0). */
uint8_t *g_temp_watch8 = nullptr;
int g_temp_watch8_len = 0;
/* TEMP: the Ray renderer's destination buffer, set by the 4C40 probe. */
uint8_t *g_ray_target_base = nullptr;
int g_ray_target_rows = 0;
/* TEMP: scene-copy row checksums (see runtime.h). */
uint32_t g_copy_src_ck[200];
uint32_t g_copy_dst_ck[200];
uint8_t *g_copy_src_row0 = nullptr;
uint8_t *g_copy_dst_row0 = nullptr;
uint32_t g_copy_pitch = 320;
unsigned g_copy_n = 0;

/* TEMP: selector-granular room-record write watch (see runtime.h). Off by default. */
uint16_t g_rec_watch_sel = 0;
int g_rec_watch_budget = 0;
uint32_t g_rec_watch_lo = 0, g_rec_watch_hi = 0x3FF;
/* TEMP: arm the record write-watch from env (selector to watch, write budget). */
static struct RecWatchArm {
    RecWatchArm() {
        if (const char *e = std::getenv("ITSDEMO_RECWATCH")) {
            g_rec_watch_sel = (uint16_t)std::strtol(e, nullptr, 0);
            const char *b = std::getenv("ITSDEMO_RECWBUDGET");
            g_rec_watch_budget = b ? (int)std::strtol(b, nullptr, 0) : 200;
            /* TEMP: restrict the watch to an offset window, "lo-hi". */
            if (const char *w = std::getenv("ITSDEMO_RECWOFF")) {
                g_rec_watch_lo = (uint32_t)std::strtol(w, nullptr, 0);
                const char *d = std::strchr(w, '-');
                g_rec_watch_hi = d ? (uint32_t)std::strtol(d + 1, nullptr, 0) : g_rec_watch_lo;
            }
        }
    }
} g_rec_watch_arm;

/* TEMP: pointer-range watch state (see runtime.h ptr_watch_note). */
uint16_t g_ptr_watch_sel = 0;
uint32_t g_ptr_watch_lo = 0, g_ptr_watch_hi = 0xFFFFFFFFu;
int g_ptr_watch_budget = 0;
int g_ptr_watch_skip = 0;
int g_ptr_watch_nz = 0;
static struct PtrWatchArm {
    PtrWatchArm() {
        if (const char *e = std::getenv("ITSDEMO_PTRWATCH")) {
            g_ptr_watch_sel = (uint16_t)std::strtol(e, nullptr, 0);
            if (std::getenv("ITSDEMO_PTRWNONZERO"))
                g_ptr_watch_nz = 1;
            const char *b = std::getenv("ITSDEMO_PTRWBUDGET");
            g_ptr_watch_budget = b ? (int)std::strtol(b, nullptr, 0) : 60;
            if (const char *s = std::getenv("ITSDEMO_PTRWSKIP"))
                g_ptr_watch_skip = (int)std::strtol(s, nullptr, 0);
            if (const char *w = std::getenv("ITSDEMO_PTRWOFF")) {
                g_ptr_watch_lo = (uint32_t)std::strtol(w, nullptr, 0);
                const char *d = std::strchr(w, '-');
                g_ptr_watch_hi = d ? (uint32_t)std::strtol(d + 1, nullptr, 0) : g_ptr_watch_lo;
            }
        }
    }
} g_ptr_watch_arm;

/* TEMP: value watch state. */
unsigned g_val_watch[4];
int g_val_watch_n = 0;
int g_val_watch_budget = 0;
static struct ValWatchArm {
    ValWatchArm() {
        const char *e = std::getenv("ITSDEMO_RECWVAL");
        if (!e)
            return;
        while (*e && g_val_watch_n < 4) {
            char *d = nullptr;
            g_val_watch[g_val_watch_n++] = (unsigned)std::strtoul(e, &d, 0);
            if (!d || !*d)
                break;
            e = (*d == ',') ? d + 1 : d;
        }
        const char *b = std::getenv("ITSDEMO_RECWBUDGET");
        g_val_watch_budget = b ? (int)std::strtol(b, nullptr, 0) : 12;
    }
} val_watch_arm;

/* Which segment handles the program created (see runtime.h). Records are 8 bytes
   at (handle & 0xFFF8) in the table named by DS:AA8E. */
uint8_t g_seg_record[0x10000];

void seg_record_note(uint16_t seg, uint32_t off)
{
    if (g.w_aa8e != 0 && seg == g.w_aa8e)
        g_seg_record[off & 0xFFF8u] = 1;
}
int g_no_watch = 0; /* TEMP: set from ITSDEMO_NOWATCH by the loader */
int g_wall320_calls = 0;         /* TEMP */
const char *g_w32_last = "-";    /* TEMP: module of the innermost .32 far call */
int g_w32_de = 0;                /* TEMP: divide-by-zero #DE aborts taken */
unsigned g_w32_last_ip = 0;      /* TEMP: last .32 dispatch, for the drift report */
unsigned g_w32_last_slot = 0;
unsigned g_w32_last_sp_before = 0;
unsigned g_w32_last_sp_after = 0;
int g_w32_last_de = 0;
unsigned g_do_calls = 0; /* TEMP */
unsigned g_do_gated = 0;
unsigned g_do_ssr = 0, g_do_vsr = 0, g_do_skip = 0;
unsigned g_do_ssr_cull = 0, g_do_ssr_plot = 0;
unsigned g_do_vsr_cull = 0, g_do_vsr_plot = 0;
unsigned g_do_vrspr = 0;
unsigned g_do_vrspr_ip = 0;

/* WALL_320 module-ds limit guard (see runtime.h).  Disarmed by default;
   call_far32_mem arms it only while a WALL_320 entry runs. */
uint16_t g_w32_guard_sel = 0xFFFF;
uint32_t g_w32_guard_limit = 0xFFFFFFFF;
int g_w32_gp = 0; /* TEMP: past-limit accesses redirected */

/* Past-limit module ds accesses are reported but still served through the DSEG
   alias.  Triton builds WALL_320's ds with SetSeg(GetAdr(DSEG)+0x3AE0, 0x2E03),
   so the limit is the EXE's own bookkeeping for the G area, not a hardware
   boundary the module respects: WALL_320_6110 reads [esi*2+0xEA0] with esi up
   to 0x2152, well past 0x2E03 but inside the DATA the alias points at.
   Redirecting those reads to a zero page made the WALL_320_F70 probe
   word[0x5144] == word[0x5146] compare equal, which started the descending
   fill that overwrote the dispatch slot table at module ds 0x2A38. */
void w32_note_oob(uint32_t off) {
    if (g_w32_gp < 20) {
        ++g_w32_gp;
        temp_printf("TEMP wall320 OOB: off=%05X esi=%08X ebx=%08X eax=%08X "
                    "ecx=%08X edx=%08X edi=%08X ebp=%08X\n",
                    off, l_esi, l_ebx, l_eax, l_ecx, l_edx, l_edi, l_ebp);
        temp_backtrace(1, 10);
    }
}

/* The real CPU faults here; call_far32_mem's SEH handler catches W32_LIMIT_FAULT_CODE
   and abandons the draw op the way the Triton #DE handler does. */
[[noreturn]] void w32_fault(uint32_t off) {
    w32_note_oob(off);
    RaiseException(W32_LIMIT_FAULT_CODE, 0, 0, nullptr);
    /* RaiseException returns only if an unhandled-filter path let it through; that
       would silently resume the faulting access, so make it fatal instead. */
    std::abort();
}

/* TEMP: budgeted trace printf (see runtime.h). The budget counts every line whose
   format starts with "TEMP" after optional indentation (the indented "  TEMP ..."
   formats used to slip past the strncmp and print unbounded). Default 0: a plain run
   writes no trace lines; ITSDEMO_TBUDGET=<n> turns them back on for a debug run. */
int temp_printf(const char *fmt, ...)
{
    (void)fmt;
    return 0;
}

/* TEMP: symbolized host backtrace (host stack = lifted-C++ call chain). */
void temp_backtrace(unsigned skip, unsigned frames)
{
    (void)skip;
    (void)frames;
}

/* TEMP: WALL_320_DC9 / WALL_320_E23 link a C/F record into head[esi/2] and set its
   row count (ecx) and (planeY<<16|id) in eax. Report the tall records so the builder
   that emits a full-height strip can be identified from the host stack. */
void temp_dcfemit_probe(const char *tag, uint32_t eax, uint32_t ecx, uint32_t esi,
                        uint32_t rec)
{
    (void)tag;
    (void)eax;
    (void)ecx;
    (void)esi;
    (void)rec;
}

/* TEMP: the raw copy sites bypass the Mem* setters. */
void temp_watch_block(const void *dst, size_t n, const char *why)
{
    (void)dst;
    (void)n;
    (void)why;
}

/* TEMP: symbolize and print captured native frames. */
static void temp_dump_frames(void **frames, unsigned n)
{
    (void)frames;
    (void)n;
}

/* TEMP: log the write and a symbolized native stack (who wrote to the watched slot). */
void temp_watch_hit(uint8_t *p, int size, unsigned long long v, uint16_t aseg, uint32_t aoff)
{
    (void)p;
    (void)size;
    (void)v;
    (void)aseg;
    (void)aoff;
}

/* TEMP: watch the Triton segment-table selector (DS:AA8E). WALL_320's ds alias and
   every PMVMM window lookup read their descriptors through it, so a stray write to
   it turns the whole far-arena model inside out. Report the unit exit that first
   shows the change, with the native stack. */
void temp_aa8e_check(uint16_t unit_cs, bool entry)
{
    (void)unit_cs;
    (void)entry;
}

/* TEMP: count writes into the video buffer and name the first few writers, so we can
   tell "the rasterizer never runs" apart from "it runs but writes the wrong place". */
uint32_t g_vram_writes = 0;
uint32_t g_vram_lo = 0xFFFFFFFFu, g_vram_hi = 0;
bool g_far_on = false;
uint8_t *g_far_lo = nullptr, *g_far_hi = nullptr;
uint32_t g_far_writes = 0;
uint32_t g_far_hist[256] = {};
FarSegStat g_far_segs[kFarSegMax] = {};
int g_nfar_segs = 0;

/* Screen geometry per GraphMode, from InitGraphMode (file 0x668): the pitch each
   branch stores in g.Modulo and the pixel size from the DS:0xF42/DS:0xF52 word
   tables. Modes 0-2 keep the planar pitch 160 (the host never runs them).
   refresh_hz is the standard CRTC/VESA panel rate that the EXE's 0x3DA retrace
   wait would see; 0 where the guest never sets the mode (the seam wait keeps the
   70 Hz default). Only GraphMode 3 (320x200) and VESA 0x101 (640x480) are set. */
const ScreenMode *ScreenModeForGraphMode(uint16_t graph_mode)
{
    static const ScreenMode kModes[] = {
        { 320, 200, 160,  70.0, "BIOS mode 13h, SetMode(9), planar pitch 160" },
        { 320, 400, 160,  70.0, "BIOS mode 13h, SetMode(0), planar pitch 160" },
        { 640, 400, 160,  70.0, "VESA_SetMode(0x200) then 0x201" },
        { 320, 200, 320,  70.0, "BIOS mode 13h, GetLinearScreen(0xFC82)" },
        { 640, 480, 640,  60.0, "VESA_SetMode(0x101), GetLinearScreen(0x4B502)" },
        { 800, 600, 800,  0.0,  "VESA_SetMode(0x103), GetLinearScreen(0x75942)" },
        { 1024, 768, 1024, 0.0, "VESA_SetMode(0x105), GetLinearScreen(0xC0802)" },
        { 640, 480, 1280, 60.0, "VESA_SetMode(0x111), 16-bit, GetLinearScreen(0x96A04)" },
    };
    return graph_mode < (sizeof(kModes) / sizeof(kModes[0])) ? &kModes[graph_mode] : nullptr;
}

/* The geometry the video window really holds. See the comment in runtime.h: the
   guest changes the real display two ways and only one of them is GraphMode. */
DisplayMode g_display = { 320, 200, 320, 70.0, "startup default (GraphMode 3)" };

static void display_apply(int w, int h, int pitch, double hz, const char *src)
{
    if (g_display.width == w && g_display.height == h && g_display.pitch == pitch &&
        g_display.refresh_hz == hz)
        return;
    /* Capture the outgoing frame at its own geometry before the mode changes, so
       the run leaves a self-describing BMP per mode transition. The buffer holds
       the frame painted for the old mode, not the new one. */
    g_display = { w, h, pitch, hz, src };
}

void DisplaySetGraphMode(unsigned short graph_mode)
{
    const ScreenMode *m = ScreenModeForGraphMode(graph_mode);
    if (m)
        display_apply(m->width, m->height, m->pitch, m->refresh_hz, m->how);
}

void DisplaySetVesa(unsigned short mode_bx)
{
    /* The 8-bit-per-pixel VESA modes Triton offers, matching the GraphMode table
       above (the mode number's low byte is the mode index, 1 is the 8bpp variant).
       An unlisted mode leaves the geometry alone; the guest only ever sets 0x101. */
    static const struct { unsigned short mode; int w, h, pitch; double hz; const char *src; } kVesa[] = {
        { 0x100, 320, 400, 320, 70.0, "VESA_SetMode(0x100) 320x400x8" },
        { 0x101, 640, 480, 640, 60.0, "VESA_SetMode(0x101) 640x480x8" },
        { 0x103, 800, 600, 800, 0.0,  "VESA_SetMode(0x103) 800x600x8" },
        { 0x105, 1024, 768, 1024, 0.0, "VESA_SetMode(0x105) 1024x768x8" },
        { 0x111, 640, 480, 1280, 60.0, "VESA_SetMode(0x111) 640x480x16" },
    };
    for (const auto &m : kVesa) {
        if ((mode_bx & 0x0FFF) == m.mode) {
            display_apply(m.w, m.h, m.pitch, m.hz, m.src);
            return;
        }
    }
    (void)mode_bx;
}

/* BytesPerLine the VESA mode-info block must report for a mode, or 0 when the
   mode is not in the table above. */
int VesaPitch(unsigned short mode_bx)
{
    switch (mode_bx & 0x0FFF) {
    case 0x100: return 320;
    case 0x101: return 640;
    case 0x103: return 800;
    case 0x105: return 1024;
    case 0x111: return 1280;
    default:    return 0;
    }
}

void vram_note(uint8_t *p, int size, unsigned long long v)
{
    ++g_vram_writes;
    const uint32_t off = static_cast<uint32_t>(p - (far_arena + kVramOff));
    if (off < g_vram_lo) g_vram_lo = off;
    if (off + static_cast<uint32_t>(size) > g_vram_hi) g_vram_hi = off + size;
    static int shown = 0;
    if (++shown > 12)
        return;
    const int pitch = VideoMode().pitch;
    temp_printf("TEMP VRAMW #%u off=%06X (%u,%u) size=%d val=%08llX cs=%04X ds=%04X es=%04X "
                "gs=%04X sp=%04X bp=%04X 32=%s:%08X\n",
                shown, off, off % static_cast<unsigned>(pitch), off / static_cast<unsigned>(pitch), size, v,
                static_cast<unsigned>(cpu.cs), static_cast<unsigned>(cpu.ds),
                static_cast<unsigned>(cpu.es), static_cast<unsigned>(cpu.gs),
                static_cast<unsigned>(cpu.sp), static_cast<unsigned>(cpu.bp.p.lo.w),
                g_w32_last, g_w32_last_ip);
    std::fflush(stdout);
}

/* TEMP: the copy-rectangle table. nosym_2ee79 copies a rectangle (ebx bytes per row,
   edx rows) from the offscreen page into the buffer named by es; the 3D scene reaches
   the visible page only through it, so the table says which rows are delivered. */
static CopyStat g_copy_stat[96];
static int g_copy_stat_n = 0;
static uint32_t g_copy_total = 0;

void copy_stat_note(uint32_t edi, uint32_t ebx, uint32_t edx, uint16_t es)
{
    if (!g_temp_stage_entered)
        return;
    ++g_copy_total;
    for (int i = 0; i < g_copy_stat_n; ++i) {
        CopyStat &c = g_copy_stat[i];
        if (c.edi == edi && c.ebx == ebx && c.edx == edx && c.es == es) {
            ++c.n;
            return;
        }
    }
    if (g_copy_stat_n < 96) {
        CopyStat &c = g_copy_stat[g_copy_stat_n++];
        c.edi = edi;
        c.ebx = ebx;
        c.edx = edx;
        c.es = es;
        c.n = 1;
    }
}

void copy_stat_dump(const char *tag)
{
    (void)tag;
}

/* TEMP: per-rasterizer row histogram of the 3D render target. g_rowhist_lo is the
   buffer g.w_691e resolves to; only writes made while a .32 module call is active are
   counted, so the copy in nosym_2ee79 is excluded. */
bool g_rowhist_on = false;
uint8_t *g_rowhist_lo = nullptr;
unsigned g_rowhist_pitch = 320;

/* TEMP diagnostic: the ITSDEMO_ONLYVR window (see runtime.h). */
unsigned g_onlyvr_lo = 0, g_onlyvr_hi = 0;
uint8_t *g_onlyvr_base = nullptr;
RowHistKey g_rowhist[kRowHistKeys];
int g_nrowhist = 0;
uint32_t g_rowhist_total = 0;
uint8_t g_vrband[256];

void rowhist_note(const uint8_t *p, uint32_t val, int size)
{
    if (!g_rowhist_lo)
        return;
    if (p < g_rowhist_lo)
        return;
    const uint32_t d = static_cast<uint32_t>(p - g_rowhist_lo);
    if (d >= kRowHistRows * g_rowhist_pitch)
        return;
    ++g_rowhist_total;
    const char *nm = g_w32_last ? g_w32_last : "-";
    int i = 0;
    for (; i < g_nrowhist; ++i)
        if (g_rowhist[i].ip == g_w32_last_ip && std::strcmp(g_rowhist[i].name, nm) == 0)
            break;
    if (i == g_nrowhist) {
        if (g_nrowhist == kRowHistKeys)
            return;
        g_rowhist[i].ip = g_w32_last_ip;
        std::snprintf(g_rowhist[i].name, sizeof(g_rowhist[i].name), "%s", nm);
        g_rowhist[i].n = 0;
        g_rowhist[i].bad = 0;
        std::memset(g_rowhist[i].rows, 0, sizeof(g_rowhist[i].rows));
        std::memset(g_rowhist[i].vhist, 0, sizeof(g_rowhist[i].vhist));
        ++g_nrowhist;
    }
    ++g_rowhist[i].n;
    ++g_rowhist[i].rows[d / g_rowhist_pitch];
    if (g_patchmap_on && d < kRowHistRows * 640u) {
        /* A flagged index that survives to the end of the frame keeps its owner
           here; a later write clears it.  Multi-byte writes mark each byte. */
        for (int k = 0; k < size && k < 4; ++k) {
            uint32_t dd = d + static_cast<uint32_t>(k);
            if (dd >= kRowHistRows * 640u) break;
            g_patchmap[dd] = static_cast<uint8_t>(i + 1);
            g_patchmap_bad[dd] = g_patch_val[(val >> (8 * k)) & 0xFF]
                                     ? static_cast<uint8_t>(i + 1) : 0;
        }
    }
    if (g_patch_on)
        patch_note(val, size);
    if (size == 1 && g_vrband[val & 0xFF])
        ++g_rowhist[i].bad;
    /* TEMP: which colour indices does this renderer put in the target? */
    if (size == 1) {
        ++g_rowhist[i].vhist[val & 0xFF];
    } else if (size == 2) {
        ++g_rowhist[i].vhist[val & 0xFF];
        ++g_rowhist[i].vhist[(val >> 8) & 0xFF];
    } else if (size == 4) {
        ++g_rowhist[i].vhist[val & 0xFF];
        ++g_rowhist[i].vhist[(val >> 8) & 0xFF];
        ++g_rowhist[i].vhist[(val >> 16) & 0xFF];
        ++g_rowhist[i].vhist[(val >> 24) & 0xFF];
    }
}

void rowhist_dump(const char *tag)
{
    (void)tag;
}

/* TEMP: the bright blob the user marked in the middle-left of the scene. Which
   rasterizer entry puts these indices into the render target? */
bool g_patch_on = false;
uint8_t g_patch_val[256] = {};
PatchKey g_patch[kPatchKeys];
int g_npatch = 0;

void patch_note(uint32_t val, int size)
{
    bool hit = false;
    for (int k = 0; k < size && k < 4; ++k)
        if (g_patch_val[(val >> (8 * k)) & 0xFF]) {
            hit = true;
            break;
        }
    if (!hit)
        return;
    const char *nm = g_w32_last ? g_w32_last : "-";
    int i = 0;
    for (; i < g_npatch; ++i)
        if (g_patch[i].ip == g_w32_last_ip && std::strcmp(g_patch[i].name, nm) == 0)
            break;
    if (i == g_npatch) {
        if (g_npatch == kPatchKeys)
            return;
        g_patch[i].ip = g_w32_last_ip;
        std::snprintf(g_patch[i].name, sizeof(g_patch[i].name), "%s", nm);
        g_patch[i].n = 0;
        std::memset(g_patch[i].vhist, 0, sizeof(g_patch[i].vhist));
        ++g_npatch;
    }
    ++g_patch[i].n;
    for (int k = 0; k < size && k < 4; ++k) {
        const unsigned v = (val >> (8 * k)) & 0xFF;
        if (g_patch_val[v])
            ++g_patch[i].vhist[v];
    }
}

void patch_dump(const char *tag)
{
    (void)tag;
}

/* TEMP: last-writer map of the render target, dumped as ASCII art over a rect. */
bool g_patchmap_on = false;
uint8_t g_patchmap[kRowHistRows * 640];
uint8_t g_patchmap_bad[kRowHistRows * 640];
int g_patchmap_copyreset = 0;
unsigned g_patchmap_r0 = 0, g_patchmap_r1 = 0, g_patchmap_x0 = 0, g_patchmap_x1 = 0;

/* TEMP: cylinder-map renderer reachability counters.
   cfwalk: [0] C/F records visited, [1] record +0x08 < 8, [2] already used,
   [3] dispatched to nosym_29946.  cyl2979c: [0] calls, [1] dx==0 exit,
   [2] first CylMapSeg selector, [3] tail jmp to dyn_far_29912.
   cylrem: [0] DrawCylinderMapInYTabRemains entries, [1] columns scanned,
   [2] columns with YTab == 0. */
uint64_t g_cfwalk[4];
uint64_t g_cyl2979c[4];
uint64_t g_cylrem[3];
uint64_t g_brcnt[16];
uint32_t g_scnframe = 0;   /* TEMP: 320x168 commit counter (1 = first 3D frame) */
/* WALL_320_DC9 / WALL_320_E23 emit the C/F records; the record +0x08 word is the
   plane id (bit 0x4000 = 3D plane, < 8 = cylinder-map plane).  g_planeid counts
   the ids actually emitted, g_dcfemit[0]=DC9 [1]=E23. */
uint32_t g_planeid[0x80];
uint64_t g_dcfemit[2];
uint64_t g_dcfail[2];      /* arena-full bail count (0xF37C limit) */
uint32_t g_dcfarena;       /* high-water of the module [0x2B84] record pointer */

void patchmap_reset(void)
{
    std::memset(g_patchmap, 0, sizeof(g_patchmap));
    std::memset(g_patchmap_bad, 0, sizeof(g_patchmap_bad));
}

void patchmap_dump(const char *tag)
{
    (void)tag;
}

/* TEMP: the owner map as a 320x200 BMP with a fixed palette: index 0 (black) =
   no .32 renderer wrote the pixel since the last reset, so the pixel still holds
   the previous frame (the afterimage). Index 1..24 = the rowhist key that wrote
   it last; the key names are printed by PATCHMAP in the log. */
void patchmap_owner_bmp(const char *path)
{
    (void)path;
}

DispHistKey g_disp_hist[kDispHistKeys];
int g_ndisp_hist = 0;

void disp_hist_note(const char *name, unsigned ip, int de)
{
    int i = 0;
    for (; i < g_ndisp_hist; ++i)
        if (g_disp_hist[i].ip == ip && std::strcmp(g_disp_hist[i].name, name) == 0)
            break;
    if (i == g_ndisp_hist) {
        if (g_ndisp_hist == kDispHistKeys)
            return;
        g_disp_hist[i].ip = ip;
        std::snprintf(g_disp_hist[i].name, sizeof(g_disp_hist[i].name), "%s", name);
        g_disp_hist[i].n = 0;
        g_disp_hist[i].de = 0;
        ++g_ndisp_hist;
    }
    ++g_disp_hist[i].n;
    if (de)
        ++g_disp_hist[i].de;
}

void disp_hist_dump(const char *tag)
{
    (void)tag;
}

/* A far access outside the arena means a bad pointer (an uninitialized variable or a
   wrong stride). Report it instead of writing over the host heap. */
void far_oob(uint16_t seg, uint32_t off, uint32_t base)
{
    static int shown = 0;
    if (shown++ < 20)
        std::printf("  FAR OOB: sel %04X base %06X off %08X (cs=%04X ds=%04X bp=%04X)\n",
                    static_cast<unsigned>(seg), base, off,
                    static_cast<unsigned>(cpu.cs), static_cast<unsigned>(cpu.ds),
                    static_cast<unsigned>(cpu.bp.p.lo.w));
}

int g_rot_count = 0; /* TEMP: total RotateRoom calls; PageFlip dumps at ITSDEMO_ROTBMP */

void arena_oob(uint16_t seg, uint32_t off)
{
    static int shown = 0;
    static int cap = -1; /* TEMP: ITSDEMO_ARENA_MAX raises the halt cap so a frame can finish */
    if (cap == -1) {
        const char *e = std::getenv("ITSDEMO_ARENA_MAX");
        cap = e ? (int)std::strtol(e, nullptr, 0) : 200;
    }
    if (shown++ == cap) { /* TEMP: a runaway walk would otherwise fill gigabytes */
        std::printf("  ARENA OOB: too many, halting\n");
        std::fflush(stdout);
        HostHalt(160);
    }
    if (shown <= 20) {
        std::printf("  ARENA OOB: seg %04X off %08X (cs=%04X ds=%04X bp=%04X "
                    "es=%04X fs=%04X gs=%04X si=%04X di=%04X)\n",
                    static_cast<unsigned>(seg), off,
                    static_cast<unsigned>(cpu.cs), static_cast<unsigned>(cpu.ds),
                    static_cast<unsigned>(cpu.bp.p.lo.w),
                    static_cast<unsigned>(cpu.es), static_cast<unsigned>(cpu.fs),
                    static_cast<unsigned>(cpu.gs),
                    static_cast<unsigned>(cpu.si.p.lo.w),
                    static_cast<unsigned>(cpu.di.p.lo.w));
        temp_backtrace(1, 8);
    }
}

/* PMVMM window-segment resolution (see the block comment in runtime.h).
   GetAdr (unpacked 0x48EBD) reads the LDT entry Triton's SetSeg writes as:
     +0 word  limit low
     +2 word  base bits 0-15
     +4 byte  base bits 16-23
     +5 byte  access/type (bit 0 = present, cleared by nosym_39737 when unmapping)
     +6 byte  flags / limit high
     +7 byte  base bits 24-31
   The LDT is the block named by the selector at DS:AA8E; the entry of a segment
   handle is at byte offset (handle & 0xFFF8). */

/* Counts not-present faults. vmm_fault runs the guest's VMMHandler, which may
   re-map any descriptor, so the caches below key on this value. */
static uint32_t g_vmm_fault_count = 0;

/* TEMP (perf): the Triton descriptor table named by DS:AA8E is read on every window
   handle and every LDT-shadow decode, each through a full host_ptr32. Cache the
   table's host POINTER, keyed by the selector, the selector's far-arena base and
   the not-present-fault counter (the fault path can FreeMem/GetDOSMem the table,
   which moves sel_base without moving the selector); the entry bytes are still read
   from live guest memory every time, so a SetSeg/Memory/nosym_392d0 rewrite is never
   missed. A table that does not resolve to a plain far-arena block with room for the
   whole slot range keeps the per-access path (the additive identity
   host_ptr32(sel,off)+d == host_ptr32(sel,off+d) only holds away from the arena
   clamp). */
static uint8_t *ldt_table_ptr()
{
    static uint16_t last_sel = 0xFFFF;
    static uint32_t last_base = 0xFFFFFFFFu;
    static uint32_t last_faults = 0xFFFFFFFFu;
    static uint8_t *p = nullptr;
    const uint16_t sel = g.w_aa8e;
    const uint32_t base = sel_base[sel];
    if (sel != last_sel || base != last_base || g_vmm_fault_count != last_faults) {
        last_sel = sel;
        last_base = base;
        last_faults = g_vmm_fault_count;
        p = nullptr;
        /* A selector with a sel_base entry resolves as far_arena + base + off (the
           window branch cannot claim it: heap selectors start above kVmmWinLast),
           which is exactly the additive form the cache needs. Anything else - the
           DSEG alias, a window handle, a paragraph segment - keeps the per-access
           path. */
        if (sel != 0 && sel_base[sel] != kSelNone) {
            uint8_t *q = far_arena + sel_base[sel];
            if (q + 0x2000u <= far_arena + kFarArenaSize)
                p = q;
        }
    }
    return p;
}

namespace {

uint8_t *vmm_entry(uint16_t seg, uint32_t *base_out, bool *present_out)
{
    const uint16_t ldt_sel = g.w_aa8e;
    if (ldt_sel == 0)
        return nullptr;
    uint8_t *tbl = ldt_table_ptr();
    uint8_t *entry = tbl ? tbl + static_cast<uint32_t>(seg & 0xFFF8u)
                         : host_ptr32(ldt_sel, static_cast<uint32_t>(seg & 0xFFF8u));
    const uint32_t base = *reinterpret_cast<uint16_t *>(entry + 2) |
                          (static_cast<uint32_t>(entry[4]) << 16) |
                          (static_cast<uint32_t>(entry[7]) << 24);
    *base_out = base;
    /* Triton's own record layout (SetSeg file 0x48C5A writes [limit lo16][base lo16]
       [base 16-23][limit 16-23][base 24-31|flags][base 24-31], and GetAdr reads
       word+2 / byte+4 / byte+7): byte+5 is a LIMIT byte, not an x86 access byte, so
       presence is simply "the entry names a linear base". AddVMMFile registers
       unmapped blocks with base 0, which is what the fault path keys on. */
    *present_out = base != 0;
    return entry;
}

}  // namespace

void vmm_fault(uint16_t seg)
{
    ++g_vmm_fault_count;
    if (g.w_1f68 == 0) /* InitSegmentNotPresentHandler never ran */
        return;
    static int shown = 0;
    if (shown++ < 20)
        std::printf("  VMM FAULT: seg %04X bank %04X\n",
                    static_cast<unsigned>(seg), static_cast<unsigned>(g.w_a1c0));
    /* The EXE's segment-not-present stub (5007:06DB) far-calls the recorded handler
       with the faulting segment as its only word argument. The handler clobbers the
       registers, so the interrupted access resumes with them intact.
       The fault is a CPU trap, so the whole 32-bit GPR set survives it: the 32-bit
       renderers keep their U/V accumulators and steps in the high halves of
       EAX/EBX/ECX/EDX/ESI/EDI/EBP across a texel read, and restoring only the low
       halves zeroes those values and corrupts the span. */
    const uint32_t eax = l_eax, ebx = l_ebx, ecx = l_ecx, edx = l_edx;
    const uint32_t esi = l_esi, edi = l_edi, ebp = l_ebp;
    const uint16_t ds = l_ds, es = l_es, fs = l_fs, gs = l_gs;
    /* A real not-present fault is a CPU trap: the handler runs on its own frames and
       returns through iretd, so SS:SP and BP of the interrupted code are untouched. */
    const uint16_t bp = l_bp, sp = l_sp;
    push(seg);
    push(0);
    push(g.w_1f6a);
    /* A 32-bit module can fault here with DS set to its own data area (WALL_320
       uses a DSEG+0x3AE0 alias), but the PMVMM handler is 16-bit code whose
       globals are DS-relative from the program's DSEG. The real trap loads the
       TCB's DS for the handler and restores the interrupted DS on iretd. */
    l_ds = kDataSeg;
    VMMHandler();
    /* TEMP A/B: ITSDEMO_VMMFIX=0 restores the old 16-bit-only save, so the
       effect of the 32-bit save on the rendered picture can be measured. */
    static const bool vmmfix = [] {
        const char *e = std::getenv("ITSDEMO_VMMFIX");
        return !(e && e[0] == '0');
    }();
    if (vmmfix) {
        l_eax = eax; l_ebx = ebx; l_ecx = ecx; l_edx = edx;
        l_esi = esi; l_edi = edi; l_ebp = ebp;
    } else {
        l_ax = static_cast<uint16_t>(eax); l_bx = static_cast<uint16_t>(ebx);
        l_cx = static_cast<uint16_t>(ecx); l_dx = static_cast<uint16_t>(edx);
        l_si = static_cast<uint16_t>(esi); l_di = static_cast<uint16_t>(edi);
    }
    l_ds = ds; l_es = es; l_fs = fs; l_gs = gs;
    l_bp = bp; l_sp = sp;
}

uint8_t *vmm_window_ptr(uint16_t seg, uint32_t off)
{
    for (int attempt = 0; attempt < 8; ++attempt) {
        uint32_t base = 0;
        bool present = false;
        if (!vmm_entry(seg, &base, &present))
            return nullptr;
        if (present) {
            if (g_seg_linear[seg]) {
                /* SetSeg pointed this window handle at the program image; its base
                   is a guest-linear (arena) address, not a far_arena offset. */
                const uint32_t a = base + off;
                if (a >= kArenaSize) {
                    arena_oob(seg, off);
                    return arena + (kArenaSize - 1);
                }
                return arena + a;
            }
            if (base >= kFarArenaSize) {
                far_oob(seg, off, base);
                return far_arena + (kFarArenaSize - 1);
            }
            const uint32_t a = base + off;
            if (a >= kFarArenaSize) {
                far_oob(seg, off, base);
                return far_arena + (kFarArenaSize - 1);
            }
            return far_arena + a;
        }
        vmm_fault(seg);
    }
    static int shown = 0;
    if (shown++ < 5)
        std::printf("  VMM FAULT LOOP: seg %04X bank %04X\n",
                    static_cast<unsigned>(seg), static_cast<unsigned>(g.w_a1c0));
    return nullptr;
}

/* PMVMM per-file block selectors (the ES/FS values stored in HDO/HDC tables).
   AddVMMFile (413D:0A6E) registers each file's blocks with nosym_392d0, which
   writes an 8-byte entry into the file's combined block (DS:A184[bank], the
   table GetDOSMem'd at 413D:0AE1) at byte offset (sel & 0xFFF8); the selector
   runs from DS:A174[bank]'s first value (4 after ClearVMM) up in SelectorInc
   steps. The base sits at entry[2]/[4]/[7] exactly like GetAdr's LDT entry:
   AddVMMFile registers base 0 (not mapped), and the segment-not-present fault
   path (VMMHandler -> nosym_3949a) reads the block from the megafile into the
   VMM heap and rewrites the entry with the heap address. A selector is only
   routed here when the active bank's file-info block (DS:A1B4, stride 0x38)
   claims it, so program unit segments in the same numeric range still decode
   as plain paragraphs. */
uint8_t *vmm_block_ptr(uint16_t seg, uint32_t off)
{
    const uint16_t bank = g.w_a1c0;
    static int shown_decline = 0;
    auto decline = [&](const char *why) {
        (void)why;
        (void)shown_decline;
        return nullptr;
    };
    if (bank > 7)
        return decline("bank");
    const uint16_t counter = mem16(kDataSeg, static_cast<uint16_t>(0xA174 + bank * 2));
    if (seg >= counter)
        return decline("counter");
    const uint16_t info_seg = mem16(kDataSeg, 0xA1B4 + 2);
    const uint16_t info_off = mem16(kDataSeg, 0xA1B4);
    if (info_seg == 0)
        return decline("info");
    const uint16_t a1ca = g.w_a1ca;

    /* TEMP (perf): the claim test below is an existential over the bank's file-info
       entries (fileidx==bank && first!=0xffff && first<=seg), i.e. seg >= the smallest
       such `first`. Run 7878 profiled 355M resolutions here (38.5% of the free-run)
       and the loop paid one host_ptr32 per entry on every call, so cache that minimum
       per bank. No host pointer is cached: the minimum is recomputed from freshly
       resolved entries whenever the guest words the slow path reads change (bank, its
       selector counter, the file-info block pointer, the entry count, the descriptor
       table selector) or whenever a not-present fault ran (vmm_fault runs the guest
       handler, which may re-map anything). The 0xFFFF "no entry" sentinel cannot
       collide with a real selector: host_ptr32 routes only seg < 0x2000 here. */
    struct BankClaim {
        uint16_t bank = 0xFFFF, counter = 0, info_seg = 0, info_off = 0, a1ca = 0, ldt = 0;
        uint32_t faults = 0, info_base = 0xFFFFFFFFu;
        uint16_t min_first = 0xFFFF;
    };
    static BankClaim bc[8];
    BankClaim &b = bc[bank];
    if (b.bank != bank || b.counter != counter || b.info_seg != info_seg ||
        b.info_off != info_off || b.a1ca != a1ca || b.ldt != g.w_aa8e ||
        b.info_base != sel_base[info_seg] || b.faults != g_vmm_fault_count) {
        b.bank = bank; b.counter = counter; b.info_seg = info_seg;
        b.info_off = info_off; b.a1ca = a1ca; b.ldt = g.w_aa8e;
        b.info_base = sel_base[info_seg];
        b.faults = g_vmm_fault_count;
        b.min_first = 0xFFFF;
        for (unsigned i = 0; i < a1ca; ++i) {
            const uint8_t *fi = host_ptr32(info_seg, static_cast<uint32_t>(info_off) + i * 0x38u);
            const uint16_t first = *reinterpret_cast<const uint16_t *>(fi + 8);
            const uint16_t fileidx = *reinterpret_cast<const uint16_t *>(fi + 0xa);
            if (fileidx == bank && first != 0xffff && first < b.min_first)
                b.min_first = first;
        }
    }
    if (seg < b.min_first)
        return decline("claim");
    const uint16_t tbl_off = mem16(kDataSeg, static_cast<uint16_t>(0xA184 + bank * 2));
    const uint16_t tbl_seg = mem16(kDataSeg, static_cast<uint16_t>(0xA184 + bank * 2 + 2));
    if (tbl_seg == 0)
        return decline("table");
    /* TEMP (perf): the block table's host pointer, keyed by the bank's two table
       words, the table selector's far-arena base and the not-present-fault counter
       (the fault path GetDOSMem's this block lazily and can re-allocate it). The
       entry bytes are still read from live guest memory on every access, so the
       fault path's rewrite of an entry is picked up immediately. */
    static uint16_t tm_bank = 0xFFFF, tm_seg = 0, tm_off = 0;
    static uint32_t tm_base = 0xFFFFFFFFu, tm_faults = 0xFFFFFFFFu;
    static uint8_t *tm_p = nullptr;
    auto blk_tbl = [&]() -> uint8_t * {
        const uint32_t sb = sel_base[tbl_seg];
        if (tm_bank != bank || tm_seg != tbl_seg || tm_off != tbl_off ||
            tm_base != sb || tm_faults != g_vmm_fault_count) {
            tm_bank = bank; tm_seg = tbl_seg; tm_off = tbl_off;
            tm_base = sb; tm_faults = g_vmm_fault_count;
            tm_p = nullptr;
            if (sb != kSelNone) {
                uint8_t *q = far_arena + sb + tbl_off;
                if (q + 0x2000u <= far_arena + kFarArenaSize)
                    tm_p = q;
            }
        }
        return tm_p;
    };
    for (int attempt = 0; attempt < 64; ++attempt) {
        uint8_t *tblp = blk_tbl();
        uint8_t *entry = tblp ? tblp + (seg & 0xFFF8u)
                              : host_ptr32(tbl_seg, static_cast<uint32_t>(tbl_off) + (seg & 0xFFF8u));
        const uint32_t base = *reinterpret_cast<uint16_t *>(entry + 2) |
                              (static_cast<uint32_t>(entry[4]) << 16) |
                              (static_cast<uint32_t>(entry[7]) << 24);
        if (base != 0) {
            const uint32_t a = base + off;
            if (a >= kFarArenaSize || base >= kFarArenaSize) {
                far_oob(seg, off, base);
                return far_arena + (kFarArenaSize - 1);
            }
            return far_arena + a;
        }
        vmm_fault(seg);
    }
    static int shown = 0;
    if (shown++ < 5)
        std::printf("  VMM BLOCK FAULT LOOP: seg %04X bank %04X\n",
                    static_cast<unsigned>(seg), static_cast<unsigned>(bank));
    return nullptr;
}

/* SetSeg (0x48C5A), Memory (0x48E58) and nosym_392d0 record the linear base of every
   segment they (re)point in the Triton descriptor table at DS:AA8E, the same table
   GetAdr (0x48EBD) reads: base = entry[2] | entry[4]<<16 | entry[7]<<24 at byte offset
   (sel & 0xFFF8). The host only mirrors the blocks it allocates itself (GetDOSMem's
   set_heap_desc), so a selector Triton points at a VMM heap page - the heap window
   selector DS:A95C that Memory returns - still decodes as plain paragraphs, and the
   swap block the fault path unpacks through it lands outside the far arena where the
   per-file block table says it is. Decode the entry the way GetAdr does. Entries that
   are absent (table not allocated yet), zero (not mapped) or outside the far arena (a
   DPMI host selector, e.g. the one SetSeg writes for the program's own data) keep the
   plain paragraph model. */
const uint16_t kProgSegs[4] = { 0x0810, 0x55B0, 0x57BC, 0x62ED };

uint32_t ldt_shadow_base(uint16_t seg)
{
    if (g.w_aa8e == 0 || sel_base[g.w_aa8e] == kSelNone)
        return kSelNone;
    /* The program's own segments are described in the image (for GetSegAdr)
       but their bytes are in the arena, not the far arena: keep seg<<4. */
    for (uint16_t ps : kProgSegs)
        if (ps == seg)
            return kSelNone;
    const uint8_t *tbl = ldt_table_ptr();
    const uint8_t *e = tbl ? tbl + static_cast<uint32_t>(seg & 0xFFF8u)
                           : host_ptr32(g.w_aa8e, static_cast<uint32_t>(seg & 0xFFF8u));
    const uint32_t base = *reinterpret_cast<const uint16_t *>(e + 2) |
                          (static_cast<uint32_t>(e[4]) << 16) |
                          (static_cast<uint32_t>(e[7]) << 24);
    if (base == 0 || base >= kFarArenaSize)
        return kSelNone;
    return base;
}

/* True when the LDT-shadow descriptor for `seg` is a byte-granular ALIAS of the
   program's own DSEG: SetSeg(GetAdr(DSEG)+0x3AE0, limit 0x2E03) is how the 16-bit
   Init* units hand a 32-bit module its ds = the G area.  Triton's heap-window
   selectors (0088 etc.) point at the same linear range but are 4KB-granular with
   a 0xFFFF limit, so the granularity bit and the exact limit separate them. */
bool ldt_shadow_dseg_alias(uint16_t seg, uint32_t &rel)
{
    if (g.w_aa8e == 0 || sel_base[g.w_aa8e] == kSelNone)
        return false;
    /* The image's own segments (and the 16-bit caller's stack segment 0x62ED) are
       paragraph segments: their bytes are arena + seg<<4 no matter what the table
       slot at (seg & 0xFFF8) happens to hold. */
    for (uint16_t ps : kProgSegs)
        if (ps == seg)
            return false;
    /* Only a handle the program actually created (SetSeg / SetSegLenType wrote its
       record) may be read as a descriptor. Unallocated slots hold unrelated table
       bytes, which decoded as a DSEG alias and sent the module's stack writes into
       the G area (they landed on DS:AA8E itself). */
    if (!g_seg_record[seg & 0xFFF8u])
        return false;
    const uint8_t *tbl = ldt_table_ptr();
    const uint8_t *e = tbl ? tbl + static_cast<uint32_t>(seg & 0xFFF8u)
                           : host_ptr32(g.w_aa8e, static_cast<uint32_t>(seg & 0xFFF8u));
    if (e[6] & 0x80)
        return false;
    const uint32_t base = *reinterpret_cast<const uint16_t *>(e + 2) |
                          (static_cast<uint32_t>(e[4]) << 16) |
                          (static_cast<uint32_t>(e[7]) << 24);
    const uint32_t limit = *reinterpret_cast<const uint16_t *>(e) |
                           ((static_cast<uint32_t>(e[6]) & 0x0Fu) << 16);
    /* UtilInit SetSeg(GetAdr(DSEG)+0x3AE0, limit 0x2E03). */
    if (base != kDsegLinear + 0x3AE0u || limit != 0x2E03u)
        return false;
    rel = 0x3AE0u;
    return true;
}

/* Heap blocks the game allocates through GetDOSMem. The EXE is a DPMI client, so
   those blocks are DPMI selectors, not paragraphs: see host_ptr32 in runtime.h.
   16 MB because the VMM heap (MaximumHeapSize, up to 12 MB) is one of these blocks and
   its linear base has to fit the 20-bit base field of a Triton segment descriptor. */
uint8_t far_arena[kFarArenaSize];
uint32_t sel_base[0x10000];

uint8_t g_seg_linear[0x10000];
uint32_t g_image_end;

/* GetAdr's DX:AX for the last program-unit segment it resolved. */
static uint32_t g_unit_lin;
static int g_unit_lin_valid;

void ldt_shadow_program_desc(uint16_t seg)
{
    if (g.w_aa8e == 0)
        return;
    const uint32_t base = (uint32_t(seg) << 4);
    if (base < kImageLinearBase || base >= g_image_end)
        return;
    uint8_t *e = host_ptr32(g.w_aa8e, seg);
    if (!e)
        return;
    if (e[2] | e[3] | e[4] | e[7])   /* base already set: leave it alone */
        return;
    const uint32_t limit = g_image_end - base - 1;
    e[0] = uint8_t(limit);
    e[1] = uint8_t(limit >> 8);
    e[2] = uint8_t(base);
    e[3] = uint8_t(base >> 8);
    e[4] = uint8_t(base >> 16);
    e[5] = 0x9A;                     /* code, like the kProgSegs entries */
    e[6] = 0x80;                     /* 4 KiB granularity, as Triton's SetSeg sets */
    e[7] = uint8_t(base >> 24);
    g_seg_linear[seg] = 1;
}

void getadr_note_unit_lin(uint32_t lin)
{
    g_unit_lin = lin;
    g_unit_lin_valid = 1;
}

void setseg_note_desc(uint16_t ldt_sel, uint16_t slot)
{
    if (!g_unit_lin_valid)
        return;
    uint8_t *e = host_ptr32(ldt_sel, slot);
    if (!e)
        return;
    const uint32_t base = uint32_t(e[2]) | (uint32_t(e[3]) << 8) |
                          (uint32_t(e[4]) << 16) | (uint32_t(e[7]) << 24);
    if (base != g_unit_lin)
        return;
    g_seg_linear[slot] = 1;
}

namespace {
struct SelBaseInit {
    SelBaseInit() {
        for (uint32_t &v : sel_base)
            v = kSelNone;
    }
} sel_base_init;
}  // namespace
IntVec int_vec[256] = {};

/* 49408 calls the XMS entry 49377 stored at DS:1F5A. AH=1 request HMA,
   AH=2 release HMA, AH=3 global A20, AH=5 local A20. AL=1 is success. */
static void host_xms_entry(void)
{
    const uint8_t ah = cpu.eax.p.lo.b.h;
    if (ah == 0x01 || ah == 0x02 || ah == 0x03 || ah == 0x05)
        cpu.eax.p.lo.b.l = 0x01;
    else
        cpu.eax.p.lo.b.l = 0x00;
    ret_far(0);
}

void call_far_mem(uint16_t seg, uint16_t off) {
    const uint16_t ip = mem16(seg, off);
    const uint16_t cs = mem16(seg, static_cast<uint16_t>(off + 2));
    if (seg == kDataSeg && off == 0x1f5a) {
        push(cs);
        push(0); /* fake return frame; host_xms_entry ret_far pops it */
        host_xms_entry();
        return;
    }
    const FarFn fn = lookup_far_target(cs, ip);
    if (!fn) {
        static int shown = 0;
        if (shown++ < 20)
            std::printf("  call_far_mem: slot %04X:%04X -> unregistered target %04X:%04X (l_cs=%04X ret=%p)\n",
                        static_cast<unsigned>(seg), static_cast<unsigned>(off),
                        static_cast<unsigned>(cs), static_cast<unsigned>(ip),
                        static_cast<unsigned>(l_cs), _ReturnAddress());
        return;
    }
    push(cs);
    push(0); /* fake return frame; the target's ret_far pops it */
    fn();
}

/* .32 engine modules (data/megafile/*.32). Load32BitCode allocates one DOS block per module
   and reads the whole image into it, so the block's selector is both the module's CS and its
   DS; the loader also installs it at image+0xC4, which every entry reads back with
   `mov ds, word ptr cs:[0xc4]`. */
Module32 g_modules32[kMaxModules32];
int g_nmodules32 = 0;

void register_module32(uint16_t sel, uint32_t size, const char *name) {
    if (g_nmodules32 >= kMaxModules32) {
        std::printf("  module32: table full, %s sel %04X not registered\n",
                    name, static_cast<unsigned>(sel));
        return;
    }
    Module32 &m = g_modules32[g_nmodules32++];
    m.sel = sel;
    m.size = size;
    size_t i = 0;
    for (; i + 1 < sizeof m.name && name[i]; ++i)
        m.name[i] = name[i];
    m.name[i] = '\0';
}

const Module32 *module32_of(uint16_t sel) {
    for (int i = 0; i < g_nmodules32; ++i) {
        if (g_modules32[i].sel == sel)
            return &g_modules32[i];
    }
    return nullptr;
}

FarFn lookup_fn32(uint16_t sel, uint32_t off) {
    const Module32 *m = module32_of(sel);
    return m ? lookup_fn32_named(m->name, off) : nullptr;
}

/* TEMP: DR0 hardware watchpoint on the WALL_320 dispatch slot table (DS:0x6518).
   Armed at the first WALL_320 dispatch (after the EXE filled the table), the VEH
   logs the host RIP + PDB line of every write touching the first 4 bytes. The
   clobber pattern starts at 0x6518, so a 4-byte window catches the first writer. */
/* The in-process DR watchpoints proved unreliable (L1 silently cleared and the
   culprit write slipped through). Debug registers now belong to cdb.exe, which
   runs this process with `ba w4 itsdemo_win!g+0x68D4`. All this leaves is a log
   line marking when the first module dispatch happens. */
static void ArmSlotWatch(uint16_t seg, uint16_t off)
{
    (void)seg;
    (void)off;
}

/* 66 ff /3 call far m16:32 into a .32 module. The module's entries read their first argument
   at [bp+0xA] and end with a bare `retf` (pops EIP(4)+CS(4)), and a near-called helper reads
   [bp+6] after the same `66 c8 enter 0,0` (which pushes BP as a word). So the transition frame
   Triton builds for these calls is 8 bytes: EIP(4) then CS as a dword. The entry's enter adds
   2, which puts the args at bp+0xA and keeps the 16-bit caller's `pop/pop/leave/retf` balanced.
   CS becomes the module's selector for the duration of the call (the far retf restores it); DS is
   deliberately left as the module set it, because the 16-bit caller is the one that saves it. */
/* Call a .32 entry with `args` bytes of caller arguments. The entry pops them with its `retf N`;
   a #DE / limit abandon restores the caller stack to what that retf would leave. */
void call_far32_mem_n(uint16_t seg, uint16_t off, uint16_t args);
/* Abandon must leave SP where the callee's retf would. WALL_320:6496 is retf 0
   (slot DS:65D8); a fixed 0xE pops the saved ES in nosym_9d2b. */
static uint16_t far32_ret_args(uint16_t cs, uint32_t ip)
{
    const Module32 *m = module32_of(cs);
    if (!m)
        return 0xE;
    if (std::strcmp(m->name, "WALL_320") == 0) {
        if (ip == 0x6496)
            return 0;
        if (ip == 0x6010)
            return 6;
        return 0xE;
    }
    if (std::strcmp(m->name, "VRFLR320") == 0) {
        switch (ip) {
        case 0x41C0:
        case 0x4550:
        case 0x4C40:
        case 0x54F0:
        case 0x65EC:
            return 0;
        case 0x3D00:
        case 0x3F60:
        case 0x48E0:
        case 0x4A90:
        case 0x614C:
            return 6;
        default:
            return 0xE;
        }
    }
    if (std::strcmp(m->name, "VRSPR320") == 0 && ip == 0x1CC0)
        return 0;
    return 0xE;
}

void call_far32_mem(uint16_t seg, uint16_t off)
{
    const uint32_t ip = mem32(seg, off);
    const uint16_t cs = mem16(seg, static_cast<uint16_t>(off + 4));
    call_far32_mem_n(seg, off, far32_ret_args(cs, ip));
}

void call_far32_mem_n(uint16_t seg, uint16_t off, uint16_t args) {
    const uint32_t ip = mem32(seg, off);
    const uint16_t cs = mem16(seg, static_cast<uint16_t>(off + 4));
    const FarFn fn = lookup_fn32(cs, ip);
    if (!fn) {
        static int shown = 0;
        if (shown++ < 20)
            std::printf("  call_far32_mem: slot %04X:%04X -> unregistered target %04X:%08X\n",
                        static_cast<unsigned>(seg), static_cast<unsigned>(off),
                        static_cast<unsigned>(cs), ip);
        return;
    }
    const uint16_t sp_before = cpu.sp; /* TEMP: stack-balance audit */
    /* A module abandoned mid-draw (the WALL_320 #DE / segment-limit fault) is resumed by
       the Triton handler with iretd, which restores EVERY interrupted register. WALL_320
       sets ds=module-DS at entry and only pops it back on a normal retf, so an abandon that
       restores just sp leaks ds=6A50 into the 16-bit caller (it then reads its DS-relative
       state through the module window). Snapshot the caller's whole context here (before the
       fake-frame pushes) and restore it on abandon. */
    const Cpu cpu_save = cpu;
    g_w32_last_slot = off;
    g_w32_last_ip = ip;
    g_w32_last_sp_before = sp_before;
    g_w32_last_de = 0;
    push32(cs);
    push32(0); /* fake return frame; the target's bare `retf` pops EIP(4)+CS(4) */
    const uint16_t saved_cs = cpu.cs;
    cpu.cs = cs;
    static int t32 = 0; /* TEMP */
    if (t32 < 10 || (t32 & 0xFFF) == 0)
        temp_printf("  call32 -> %s:%08X (slot %04X:%04X sp=%04X ds=%04X)\n",
                    module32_of(cs)->name, ip, static_cast<unsigned>(seg),
                    static_cast<unsigned>(off), static_cast<unsigned>(cpu.sp),
                    static_cast<unsigned>(cpu.ds)); /* TEMP */
    ++t32;
    { /* TEMP: which block does each .32 module's DS slot resolve to at entry?
         (a G-area alias and the code block give different values for a
         self-patched operand field read through DS) */
        static int tmod[4] = {};
        const char *mn = module32_of(cs)->name;
        uint16_t s1 = 0, s2 = 0xFFFF;
        int idx = -1;
        if (std::strcmp(mn, "WALL_320") == 0) { idx = 0; s1 = 0x80; s2 = 0x82; }
        else if (std::strcmp(mn, "VRFLR320") == 0) { idx = 1; s1 = 0x78; }
        else if (std::strcmp(mn, "VRVECLIN") == 0) { idx = 2; s1 = 0xC4; }
        else if (std::strcmp(mn, "VRSPR320") == 0) { idx = 3; s1 = 0x24; }
        if (idx >= 0 && tmod[idx] < 3) {
            ++tmod[idx];
            auto rs2 = [](uint16_t s) { uint32_t b = sel_base[s]; return b == kSelNone ? ldt_shadow_base(s) : b; };
            const uint16_t v1 = fm16(cs, s1);
            temp_printf("  TEMP MODSEL %s cs=%04X base=%06X slot=%04X val=%04X base=%06X",
                        mn, static_cast<unsigned>(cs), sel_base[cs],
                        static_cast<unsigned>(s1), static_cast<unsigned>(v1), rs2(v1));
            if (s2 != 0xFFFF) {
                const uint16_t v2 = fm16(cs, s2);
                temp_printf(" slot2=%04X val=%04X base=%06X", static_cast<unsigned>(s2),
                            static_cast<unsigned>(v2), rs2(v2));
            }
            temp_printf("\n");
        }
    }
    /* The 16-bit caller brackets every rasterizer dispatch with
       `g.ZeroDivideException = 0` / `= 1` (DS:1BD7, TVR.MAP), i.e. a #DE handler is
       installed for the duration of the call. A horizontal edge makes the module's
       `idiv` of the Y delta fault, so the fault is expected and the draw op is
       abandoned. Emulate that here: catch the host divide-by-zero only inside the
       protected window, and return as a plain `retf 0xE` would have. */
    const uint32_t vram_before = g_vram_writes; /* TEMP: does this call paint anything? */
    const bool far_was_on = g_far_on;           /* TEMP */
    uint8_t *far_lo_save = g_far_lo, *far_hi_save = g_far_hi;
    const uint32_t far_w_save = g_far_writes;
    uint32_t far_hist_save[256];
    std::memcpy(far_hist_save, g_far_hist, sizeof(g_far_hist));
    FarSegStat far_segs_save[kFarSegMax];
    const int nfseg_save = g_nfar_segs;
    std::memcpy(far_segs_save, g_far_segs, sizeof(g_far_segs));
    g_far_on = true;
    g_far_lo = nullptr; g_far_hi = nullptr; g_far_writes = 0;
    std::memset(g_far_hist, 0, sizeof(g_far_hist));
    g_nfar_segs = 0;
    /* Arm the module-ds limit guard for WALL_320: Triton gave its ds a byte-granular
       0x2E03-byte window; the real CPU faults past it (abandoning off-screen walls),
       so make host_ptr32 fault too instead of aliasing into the host DataSeg. */
    const uint16_t guard_sel_save = g_w32_guard_sel;
    const uint32_t guard_lim_save = g_w32_guard_limit;
    {
        const Module32 *tm3 = module32_of(cs);
        if (tm3 && std::strcmp(tm3->name, "WALL_320") == 0) {
            const uint16_t wds0 = fm16(cs, 0x80);
            uint32_t b = 0;
            bool p = false;
            uint8_t *e = vmm_entry(wds0, &b, &p);
            if (e) {
                g_w32_guard_sel = wds0;
                g_w32_guard_limit = static_cast<uint32_t>(e[0]) |
                                    (static_cast<uint32_t>(e[1]) << 8) |
                                    ((static_cast<uint32_t>(e[6]) & 0x0Fu) << 16);
                { /* TEMP: name each new module ds descriptor once (no deref: a
                     small-limit descriptor would fault the deref outside the SEH window). */
                    static uint16_t shown_sel = 0;
                    if (shown_sel != wds0) {
                        shown_sel = wds0;
                        temp_printf("  TEMP W32DS sel=%04X bytes=%02X %02X %02X %02X %02X %02X %02X %02X"
                                    " base=%08X lim_intel=%08X lim_tri=%08X dseg=%08X f=%u cs=%04X slotp=%p\n",
                                    static_cast<unsigned>(wds0),
                                    e[0], e[1], e[2], e[3], e[4], e[5], e[6], e[7], b,
                                    static_cast<unsigned>(g_w32_guard_limit),
                                    static_cast<unsigned>(e[0] | (e[1] << 8) | (e[5] << 16)),
                                    static_cast<unsigned>(kDsegLinear),
                                    static_cast<unsigned>(g_scnframe),
                                    static_cast<unsigned>(cs),
                                    static_cast<void *>(host_ptr32(cs, 0x80)));
                    }
                }
            }
        }
    }
    /* The ramp-base watch lives in g_temp_watch2, armed at load and never
       re-armed, so nothing here has to (or may) touch g_temp_watch. */
    /* TEMP: snapshot the F70 ramp base &g+0x68D4 (module DS:0x2DF4) around every
       dispatch. The clobber deposits a host pointer there; bracketing each module
       call finds the culprit even when the write bypasses the Mem* setters. */
    const uint32_t d2df4_before =
        *reinterpret_cast<const uint32_t *>(reinterpret_cast<const uint8_t *>(&g) + 0x68D4);
    /* TEMP: snapshot the VRFLR320 module's scale globals [0x60,0xA0) around every
       dispatch. Nothing in the lifted src writes them, so find the dispatch that does. */
    static uint16_t scale_ds = 0;
    static uint32_t scale_before[16];
    {
        const Module32 *tm3s = module32_of(cs);
        if (tm3s && std::strcmp(tm3s->name, "VRFLR320") == 0)
            scale_ds = fm16(cs, 0x78); /* the module's own ds, patched at load */
        if (scale_ds) { /* TEMP: name the watched block whenever ds changes */
            static uint16_t armed_ds = 0;
            static int armed_n = 0;
            if (scale_ds != armed_ds && armed_n < 5) {
                armed_ds = scale_ds; ++armed_n;
            }
        }
    }
    if (scale_ds) {
        for (int q = 0; q < 16; ++q)
            scale_before[q] = fm32(scale_ds, (uint32_t)(0x60 + q * 4));
    }
    temp_aa8e_check(cpu.cs, true); /* TEMP: clean before the module runs? */
    __try {
        g_w32_last = module32_of(cs)->name;
        if (std::strcmp(g_w32_last, "VRSPR320") == 0) { /* TEMP */
            ++g_do_vrspr;
            g_do_vrspr_ip = ip;
        }
        fn();
    } __except (GetExceptionCode() == W32_LIMIT_FAULT_CODE ||
                (GetExceptionCode() == EXCEPTION_INT_DIVIDE_BY_ZERO &&
                 g.ZeroDivideException == 0) ? EXCEPTION_EXECUTE_HANDLER
                                             : EXCEPTION_CONTINUE_SEARCH) {
        const bool lim = GetExceptionCode() == W32_LIMIT_FAULT_CODE;
        static int tDiv = 0;
        if (tDiv++ < 10)
            temp_printf("  TEMP wall320 %s: %s:%08X slot=%04X sp=%04X->%04X (abandoned)\n",
                        lim ? "LIM" : "#DE",
                        module32_of(cs)->name, ip, static_cast<unsigned>(off),
                        static_cast<unsigned>(cpu.sp),
                        static_cast<unsigned>(static_cast<uint16_t>(sp_before + args)));
        cpu = cpu_save; /* iretd: restore every register the module clobbered (ds=module-DS etc.) */
        cpu.sp = static_cast<uint16_t>(sp_before + args);
        ++g_w32_de;
        g_w32_last_de = 1;
    }
    g_w32_guard_sel = guard_sel_save;
    g_w32_guard_limit = guard_lim_save;
    temp_aa8e_check(cpu.cs, false); /* TEMP: did the module corrupt w_aa8e? */
    { /* TEMP: report the dispatch that changed &g+0x68D4 (the F70 ramp base). */
        const uint32_t d2df4_after =
            *reinterpret_cast<const uint32_t *>(reinterpret_cast<const uint8_t *>(&g) + 0x68D4);
        static int d2df4_logged = 0;
        static bool d2df4_first = true;
        if (d2df4_first) {
            d2df4_first = false;
            temp_printf("  TEMP D2DF4 first dispatch before=%08X\n",
                        static_cast<unsigned>(d2df4_before));
            std::fflush(stdout);
        }
        if (d2df4_after != d2df4_before && d2df4_logged < 40) {
            temp_printf("  TEMP D2DF4 change by %s:%08X slot=%04X  %08X -> %08X\n",
                        module32_of(cs)->name, ip, static_cast<unsigned>(off),
                        static_cast<unsigned>(d2df4_before), static_cast<unsigned>(d2df4_after));
            std::fflush(stdout);
            ++d2df4_logged;
        }
    }
    disp_hist_note(module32_of(cs)->name, ip, g_w32_last_de); /* TEMP: dispatch census */
    if (scale_ds) { /* TEMP: report the dispatch that changed a VRFLR320 scale global */
        static int scale_logged = 0;
        for (int q = 0; q < 16; ++q) {
            const uint32_t after = fm32(scale_ds, (uint32_t)(0x60 + q * 4));
            if (after != scale_before[q] && scale_logged < 120)
                ++scale_logged;
        }
    }
    g_w32_last_sp_after = cpu.sp;
    { /* TEMP: report this call's write footprint, then restore the outer tracking state */
        const bool far_paint = g_far_on;
        const uint8_t *paint_lo = g_far_lo, *paint_hi = g_far_hi;
        const uint32_t paint_w = g_far_writes;
        uint32_t paint_hist[256];
        std::memcpy(paint_hist, g_far_hist, sizeof(paint_hist));
        FarSegStat paint_segs[kFarSegMax];
        const int paint_nfseg = g_nfar_segs;
        std::memcpy(paint_segs, g_far_segs, sizeof(paint_segs));
        g_far_on = far_was_on;
        g_far_lo = far_lo_save; g_far_hi = far_hi_save; g_far_writes = far_w_save;
        std::memcpy(g_far_hist, far_hist_save, sizeof(g_far_hist));
        g_nfar_segs = nfseg_save;
        std::memcpy(g_far_segs, far_segs_save, sizeof(g_far_segs));
        /* TEMP: census the write footprint of the wall-table dispatches (DS:0x6518 table)
           and of the floor/ceiling dispatches (DS:0x3090..0x30C6 slots, nosym_29104). */
        const bool wall_slot_range = (off >= 0x6518 && off <= 0x6518 + 0xF8);
        const bool floor_slot_range = (off >= 0x3090 && off <= 0x30C6);
        if (far_paint && (wall_slot_range || floor_slot_range)) {
            static int tPaint = 0;
            static int tPaintF = 0;
            const bool show = floor_slot_range
                ? (tPaintF < 40 || tPaintF % 400 == 0)
                : (tPaint < 60 || tPaint % 500 == 0);
            if (floor_slot_range) ++tPaintF; else ++tPaint;
            if (show) {
                const uint8_t *base = far_arena;
                static bool tSelDumped = false;   /* TEMP: map the buckets to selectors */
                if (!tSelDumped) {
                    tSelDumped = true;
                    int ns = 0;
                    for (unsigned s = 0; s < 0x10000 && ns < 120; ++s) {
                        if (sel_base[s] == kSelNone)
                            continue;
                        if (sel_base[s] >= 0x100000 && s < 0xB000)
                            continue;
                        ++ns;
                        temp_printf("  TEMP SELBASE: sel %04X -> far+%06X\n", s, sel_base[s]);
                    }
                    std::fflush(stdout);
                }
                /* The five busiest 64 KB blocks are the render target(s). */
                char hb[128] = {};
                int pos = 0;
                for (int k = 0; k < 5; ++k) {
                    int best = -1;
                    uint32_t bestn = 0;
                    for (int b = 0; b < 256; ++b)
                        if (paint_hist[b] > bestn) { bestn = paint_hist[b]; best = b; }
                    if (best < 0)
                        break;
                    paint_hist[best] = 0;
                    pos += std::snprintf(hb + pos, sizeof(hb) - pos, " %05X0000:%u",
                                        static_cast<unsigned>(best), bestn);
                }
                temp_printf("  TEMP wall320 PAINT: %s:%08X slot=%04X vramw=%u farw=%u far=%06X..%06X de=%d hist:%s\n",
                            module32_of(cs)->name, ip, static_cast<unsigned>(off),
                            g_vram_writes - vram_before, paint_w,
                            paint_lo ? static_cast<unsigned>(paint_lo - base) : 0u,
                            paint_hi ? static_cast<unsigned>(paint_hi - base) : 0u,
                            g_w32_last_de, hb);
                 // Which segment carried each write (with the segment-relative offset range).
                 for (int k = 0; k < paint_nfseg; ++k) {
                     const uint32_t sb2 = sel_base[paint_segs[k].sel];
                     const uint8_t *ee = (g.w_aa8e && sel_base[g.w_aa8e] != kSelNone)
                         ? host_ptr32(g.w_aa8e, static_cast<uint32_t>(paint_segs[k].sel & 0xFFF8u))
                         : nullptr;
                     temp_printf("    TEMP seg %04X n=%u off=%06X..%06X arena=%s%06X rec=%02X%02X %02X%02X %02X%02X %02X%02X base=%08X lim=%08X\n",
                                 paint_segs[k].sel, paint_segs[k].n, paint_segs[k].lo, paint_segs[k].hi,
                                 sb2 == kSelNone ? "none+" : "base+",
                                 sb2 == kSelNone ? 0u : sb2,
                                 ee ? ee[0] : 0, ee ? ee[1] : 0, ee ? ee[2] : 0, ee ? ee[3] : 0,
                                 ee ? ee[4] : 0, ee ? ee[5] : 0, ee ? ee[6] : 0, ee ? ee[7] : 0,
                                 ee ? (static_cast<unsigned>(*reinterpret_cast<const uint16_t *>(ee + 2)) |
                                       (static_cast<unsigned>(ee[4]) << 16) | (static_cast<unsigned>(ee[7]) << 24)) : 0u,
                                 ee ? (static_cast<unsigned>(*reinterpret_cast<const uint16_t *>(ee)) |
                                       ((static_cast<unsigned>(ee[6]) & 0x0Fu) << 16)) : 0u);
                 }
                if (wall_slot_range) { /* TEMP: WALL_320 loads its working segments from module-relative slots
                   (ds:[0xE]->gs, ds:[0x14]->es, ds:[0x26]/[0x2A]->es). Show what they hold
                   and where they resolve, to name the rasterizer's destination buffer. */
                    uint16_t wds = fm16(cs, 0x80);
                    static const uint16_t tSlots[] = { 0x0E, 0x14, 0x26, 0x2A, 0x80, 0x82 };
                    char sb[256];
                    int sp2 = 0;
                    for (unsigned k = 0; k < 6; ++k) {
                        uint16_t sv = fm16(wds, tSlots[k]);
                        sp2 += std::snprintf(sb + sp2, sizeof(sb) - sp2, " [%02X]=%04X->%06X",
                                            tSlots[k], sv, sel_base[sv]);
                    }
                    const uint16_t c80 = fm16(cs, 0x80), c82 = fm16(cs, 0x82);
                    auto rs = [](uint16_t s) { uint32_t b = sel_base[s]; return b == kSelNone ? ldt_shadow_base(s) : b; };
                    temp_printf("  TEMP W32SEL: cs=%04X base=%06X raw=%02X%02X l_ds=%04X ds=%04X cs:[80]=%04X->%06X cs:[82]=%04X->%06X l_fs=%04X->%06X%s\n",
                                static_cast<unsigned>(cs), sel_base[cs],
                                *host_ptr32(cs, 0x80), *host_ptr32(cs, 0x81),
                                static_cast<unsigned>(l_ds), static_cast<unsigned>(wds),
                                static_cast<unsigned>(c80), rs(c80),
                                static_cast<unsigned>(c82), rs(c82),
                                static_cast<unsigned>(l_fs), rs(l_fs), sb);
                }
                std::fflush(stdout);
            }
        }
    }
    if (off >= 0x6518 && off <= 0x6518 + 0xF8) { /* TEMP: the interpreter expects retf 0xE */
        { /* TEMP: catch which dispatch clobbers a slot-table entry (e.g. slot 12 = 0x6578) */
            static uint32_t seenOff[32] = {};
            static uint16_t seenSel[32] = {};
            static int tClob = 0;
            for (unsigned k = 0; k < 32; ++k) {
                const uint32_t o = mem32(seg, static_cast<uint16_t>(0x6518 + k * 8));
                const uint16_t s = mem16(seg, static_cast<uint16_t>(0x6518 + k * 8 + 4));
                if (seenSel[k] && (o != seenOff[k] || s != seenSel[k]) && tClob++ < 12)
                    temp_printf("  TEMP SLOT CLOBBER: k=%u off=%04X was %04X:%08X now %04X:%08X"
                                " after slot=%04X ip=%08X\n",
                                k, static_cast<unsigned>(0x6518 + k * 8),
                                static_cast<unsigned>(seenSel[k]), seenOff[k],
                                static_cast<unsigned>(s), o,
                                static_cast<unsigned>(off), ip);
                seenOff[k] = o;
                seenSel[k] = s;
            }
        }
        static int tDrift = 0;
        const uint16_t want = static_cast<uint16_t>(sp_before + args);
        if (cpu.sp != want && tDrift++ < 30)
            temp_printf("  TEMP wall320 STACK: sp=%04X want=%04X slot=%04X ip=%08X cs=%04X\n",
                        static_cast<unsigned>(cpu.sp), static_cast<unsigned>(want),
                        static_cast<unsigned>(off), ip, static_cast<unsigned>(cs));
        /* The entries start with `and esp,-4`, which moves ESP below the 8-byte
           transition frame unless the frame was already 4-aligned. */
        static int tAlign = 0;
        if (((sp_before - 8) & 3) != 0 && tAlign++ < 10)
            temp_printf("  TEMP wall320 ALIGN: sp_before=%04X frame=%04X not 4-aligned"
                        " (slot=%04X ip=%08X)\n",
                        static_cast<unsigned>(sp_before),
                        static_cast<unsigned>(sp_before - 8),
                        static_cast<unsigned>(off), ip);
    }
    cpu.cs = saved_cs;
}

/* Tail `jmp far [mem]`: resolve the slot and tail-call. The target's retf pops
   the frame our own caller pushed, so no new return frame is built here. The
   only lifted site is dyn_far_29912 (JIT-patched cylinder-map table); its
   targets are JIT code and never resolve today, so until a target is added to
   far_targets.cpp the behavior stays the old passthrough (return, then the
   caller's manual epilogue). */
void jmp_far_mem(uint16_t seg, uint16_t off) {
    const uint16_t ip = mem16(seg, off);
    const uint16_t cs = mem16(seg, static_cast<uint16_t>(off + 2));
    const FarFn fn = lookup_far_target(cs, ip);
    if (!fn) {
        static int shown = 0;
        if (shown++ < 20)
            std::printf("  jmp_far_mem: slot %04X:%04X -> unregistered target %04X:%04X (l_cs=%04X) y0=%04X\n",
                        static_cast<unsigned>(seg), static_cast<unsigned>(off),
                        static_cast<unsigned>(cs), static_cast<unsigned>(ip),
                        static_cast<unsigned>(l_cs),
                        static_cast<unsigned>(g.w_3cfc));
        return;
    }
    fn(); /* tail call: the target returns through the frame our caller built */
}

void call_far_de_guarded(FarFn fn, uint16_t arg_bytes) {
    const Cpu cpu_save = cpu;
    __try {
        fn();
    } __except (GetExceptionCode() == EXCEPTION_INT_DIVIDE_BY_ZERO &&
                        g.ZeroDivideException == 0 ? EXCEPTION_EXECUTE_HANDLER
                                                   : EXCEPTION_CONTINUE_SEARCH) {
        static int tDe = 0;
        if (tDe++ < 10)
            temp_printf("  TEMP floor #DE: %s (abandoned)\n", g_w32_last ? g_w32_last : "?");
        cpu = cpu_save;
        cpu.sp = static_cast<uint16_t>(cpu_save.sp + 4 + arg_bytes);
        ++g_w32_de;
    }
}

/* Tail `jmp dword far [mem]` (66 FF /5). The slots at DS:0x3096..0x30C6 are
   patched at runtime by InitFloor32 with far pointers into the external VRFLR
   module, which is not embedded, so lookup_fn32 fails and the capped log is
   the only visible change over the old passthrough. */
void jmp_far32_mem(uint16_t seg, uint16_t off) {
    const uint32_t ip = mem32(seg, off);
    const uint16_t cs = mem16(seg, static_cast<uint16_t>(off + 4));
    const FarFn fn = lookup_fn32(cs, ip);
    if (!fn) {
        static int shown = 0;
        if (shown++ < 20)
            std::printf("  jmp_far32_mem: slot %04X:%04X -> unregistered target %04X:%08X\n",
                        static_cast<unsigned>(seg), static_cast<unsigned>(off),
                        static_cast<unsigned>(cs), ip);
        return;
    }
    /* A far jmp loads CS with the target's selector; the module reads its own
       selector back with `mov ds, cs:[0x78]`. */
    const uint16_t saved_cs = cpu.cs;
    cpu.cs = cs;
    /* TEMP: the floor/ceiling renderer is entered by this tail jmp, so the write
       attribution that call_far32_mem_n does has to happen here too, otherwise the
       renderer's writes are invisible to ROWHIST/DispHist. */
    const Module32 *jm3 = module32_of(cs);
    const char *jname = jm3 ? jm3->name : "?";
    const char *last_save = g_w32_last;
    const unsigned ip_save = g_w32_last_ip;
    const bool far_was_on = g_far_on;
    uint8_t *far_lo_save = g_far_lo, *far_hi_save = g_far_hi;
    const uint32_t far_w_save = g_far_writes;
    uint32_t far_hist_save[256];
    std::memcpy(far_hist_save, g_far_hist, sizeof(g_far_hist));
    FarSegStat far_segs_save[kFarSegMax];
    const int nfseg_save = g_nfar_segs;
    std::memcpy(far_segs_save, g_far_segs, sizeof(g_far_segs));
    g_w32_last = jname;
    g_w32_last_ip = ip;
    g_w32_last_de = 0;
    g_far_on = true;
    g_far_lo = nullptr; g_far_hi = nullptr; g_far_writes = 0;
    std::memset(g_far_hist, 0, sizeof(g_far_hist));
    g_nfar_segs = 0;
    __try {
        fn(); /* tail call: the target returns through the frame our caller built */
    } __finally {
        if (!_abnormal_termination())
            disp_hist_note(jname, ip, g_w32_last_de);
        { /* TEMP: report the floor jmp's write footprint. */
            static int tFj = 0;
            if (off >= 0x3090 && off <= 0x30C6 && (tFj < 40 || tFj % 400 == 0)) {
                ++tFj;
                char hb[128] = {};
                int pos = 0;
                uint32_t ph[256];
                std::memcpy(ph, g_far_hist, sizeof(ph));
                for (int k = 0; k < 4; ++k) {
                    int best = -1;
                    uint32_t bestn = 0;
                    for (int b = 0; b < 256; ++b)
                        if (ph[b] > bestn) { bestn = ph[b]; best = b; }
                    if (best < 0)
                        break;
                    ph[best] = 0;
                    pos += std::snprintf(hb + pos, sizeof(hb) - pos, " %05X0000:%u",
                                        static_cast<unsigned>(best), bestn);
                }
                temp_printf("  TEMP floorjmp PAINT: %s:%08X slot=%04X farw=%u far=%06X..%06X hist:%s\n",
                            jname, ip, static_cast<unsigned>(off), g_far_writes,
                            g_far_lo ? static_cast<unsigned>(g_far_lo - far_arena) : 0u,
                            g_far_hi ? static_cast<unsigned>(g_far_hi - far_arena) : 0u, hb);
                for (int k = 0; k < g_nfar_segs; ++k)
                    temp_printf("    TEMP fseg %04X n=%u off=%06X..%06X arena=%s%06X\n",
                                g_far_segs[k].sel, g_far_segs[k].n, g_far_segs[k].lo, g_far_segs[k].hi,
                                g_far_segs[k].arena == kSelNone ? "none+" : "base+",
                                g_far_segs[k].arena == kSelNone ? 0u : g_far_segs[k].arena);
                std::fflush(stdout);
            } else if (off >= 0x3090 && off <= 0x30C6) {
                ++tFj;
            }
        }
        g_w32_last = last_save;
        g_w32_last_ip = ip_save;
        g_far_on = far_was_on;
        g_far_lo = far_lo_save; g_far_hi = far_hi_save; g_far_writes = far_w_save;
        std::memcpy(g_far_hist, far_hist_save, sizeof(g_far_hist));
        g_nfar_segs = nfseg_save;
        std::memcpy(g_far_segs, far_segs_save, sizeof(g_far_segs));
        cpu.cs = saved_cs;
    }
}

/* ff /2 and ff /4 near indirect call/jmp through a 32-bit module-relative slot. The .32
   modules patch the displacement field of these instructions at runtime (see the table-base
   patchers), so the table base has to be read back out of the image and the target resolved
   dynamically instead of being turned into a static switch. */
static FarFn ind32_target(uint16_t seg, uint32_t addr) {
    const uint32_t target = fm32(seg, addr);
    const FarFn fn = lookup_fn32(l_cs, target);
    if (!fn) {
        static int shown = 0;
        if (shown++ < 20)
            std::printf("  ind32: slot %04X -> unregistered target %08X (cs=%04X)\n",
                        static_cast<unsigned>(addr), target, static_cast<unsigned>(cpu.cs));
    }
    return fn;
}

void call_ind32(uint16_t seg, uint32_t addr) {
    const FarFn fn = ind32_target(seg, addr);
    if (!fn)
        return;
    push32(0); /* fake near-return frame; the target's ret pops it */
    fn();
}

void jmp_ind32(uint16_t seg, uint32_t addr) {
    const FarFn fn = ind32_target(seg, addr);
    if (!fn)
        return;
    fn(); /* tail call: the frame our caller built is the one the target returns through */
}

/* Near `call ax` (ff d0) inside the current unit. The TP RTL read worker
   (55B0:07A0) dispatches its buffered reader this way. */
void call_near_ax(uint16_t target) {
    const FarFn fn = lookup_far_target(l_cs, target);
    if (!fn) {
        static int shown = 0;
        if (shown++ < 20)
            std::printf("  call_near_ax: unregistered target %04X:%04X\n",
                        static_cast<unsigned>(l_cs), static_cast<unsigned>(target));
        return;
    }
    push(0); /* fake return frame; the target's ret pops it */
    fn();
}

/* Tail `jmp reg` (ff /4). The four lifted VR_OBJ sites use the
   `pop reg ... push args ... jmp reg` idiom: reg holds the caller's return
   placeholder popped just above, so target 0 means "return to the caller with
   the pushed words left as its stack arguments" and the lifted `return;`
   finishes the job. A non-zero target is a computed jump inside CS. */
void jmp16_reg(uint16_t target) {
    if (target == 0)
        return; /* the caller's return placeholder: the lifted return follows */
    const FarFn fn = lookup_far_target(l_cs, target);
    if (!fn) {
        static int shown = 0;
        if (shown++ < 20)
            std::printf("  jmp16_reg: unregistered target %04X:%04X\n",
                        static_cast<unsigned>(l_cs), static_cast<unsigned>(target));
        return;
    }
    fn(); /* tail call: the target returns through the frame our caller built */
}

void int21() {
    uint8_t n = cpu.eax.p.lo.b.l;
    if (cpu.eax.p.lo.b.h == 0x35) {
        cpu.ebx.p.lo.w = int_vec[n].off;
        cpu.es = int_vec[n].seg;
        return;
    }
    if (cpu.eax.p.lo.b.h == 0x25) {
        int_vec[n].off = cpu.edx.p.lo.w;
        int_vec[n].seg = cpu.ds;
        return;
    }
    /* DOS file calls from the Turbo Pascal RTL file-open worker (55B0:1135)
       and its text-truncate helper (55B0:11C2). The game's data files are
       opened through the lifted file manager (HostReset etc.), never INT 21h;
       only the standard Input/Output records (handles 0/1, empty name) reach
       here. The truncate helper treats a failed read as an empty file, which
       is the correct no-op for the console handles. */
    switch (cpu.eax.p.lo.b.h) {
    case 0x3d: /* open: DS:DX -> ASCIZ name; nothing to open here */
    case 0x3c: /* create */
        cpu.cf = true;
        cpu.eax.p.lo.w = 2; /* file not found */
        return;
    case 0x44: { /* ioctl: get device attributes (AL=0, BX=handle) */
        if (n == 0 && (cpu.ebx.p.lo.w == 0 || cpu.ebx.p.lo.w == 1)) {
            cpu.cf = false;
            cpu.edx.p.lo.w = 0x8000; /* character device, stdout/stdin */
        } else {
            cpu.cf = true;
            cpu.eax.p.lo.w = 1; /* invalid function */
        }
        return;
    }
    case 0x3f: /* read: Input handle 0 is the console; no bytes are supplied */
        if (cpu.ebx.p.lo.w == 0) {
            cpu.cf = false;
            cpu.eax.p.lo.w = 0;
        } else {
            cpu.cf = true;
            cpu.eax.p.lo.w = 6; /* invalid handle */
        }
        return;
    case 0x40: { /* write: Output handle 1 is the console */
        const uint16_t handle = cpu.ebx.p.lo.w;
        const uint16_t count = cpu.cx.p.lo.w;
        if (handle != 1) {
            cpu.cf = true;
            cpu.eax.p.lo.w = (handle == 0) ? 1 : 6;
            return;
        }
        for (uint16_t i = 0; i < count; ++i)
            std::fputc(mem8(cpu.ds, (uint16_t)(cpu.edx.p.lo.w + i)), stdout);
        cpu.cf = false;
        cpu.eax.p.lo.w = count;
        return;
    }
    case 0x42: /* seek: console handles report position 0 */
        if (cpu.ebx.p.lo.w == 0 || cpu.ebx.p.lo.w == 1) {
            cpu.cf = false;
            cpu.eax.p.lo.w = 0;
            cpu.edx.p.lo.w = 0;
        } else {
            cpu.cf = true;
            cpu.eax.p.lo.w = 6; /* invalid handle */
        }
        return;
    case 0x19: /* Get Current Drive: AL = drive number (1=A). The guest program
       path is seeded as "G:\ITSDEMO.EXE" (GoProtected), so the current drive
       is G (7). GetDir (4984:24A4) turns AL+0x41 into the drive letter. */
        cpu.cf = false;
        cpu.eax.p.lo.b.l = 7;
        return;
    case 0x47: /* Get Current Directory (DL=0 default drive, DS:SI -> 66-byte
       buffer): the program directory is the root of the seeded drive, which
       DOS encodes as ".". GetDir only fails-and-sets-IOResVar if CF is set;
       the buffer content is discarded by the startup caller (nosym_43c94
       overwrites the result with DefaultDir). */
        mem8(cpu.ds, cpu.si.p.lo.w) = '.';
        mem8(cpu.ds, (uint16_t)(cpu.si.p.lo.w + 1)) = 0;
        cpu.cf = false;
        cpu.eax.p.lo.w = 0;
        return;
    }
}

void int10() {
    /* Triton's VESA convention: success is AL=0x4F with AH=0 (AX=0x004F),
       which is the reverse of the real VESA BIOS (AH=0x4F). Proven by
       VESA_Present (4119:01E8) and VESA_SetBank (4119:0015) checking AX. */
    static unsigned short s_vesa_mode = 0x101; /* last mode the guest set */
    switch (cpu.eax.p.lo.w) {
    case 0x4f00: /* Get SuperVGA Information: ES:DI -> 256-byte info block */
        mem16(cpu.es, cpu.di.p.lo.w) = 0x4556; /* 'V','E' */
        mem16(cpu.es, (uint16_t)(cpu.di.p.lo.w + 2)) = 0x4153; /* 'S','A' */
        cpu.eax.p.lo.w = 0x004f;
        return;
    case 0x4f01: /* Get SuperVGA Mode Information: ES:DI -> VESA 1.0 mode info block.
       The game only ever asks about the mode it set (0x101, 640x480x8). The word
       at +4 (WinGranularity 0x40 KB, WinSize 0x10) lands in DS:9FE8, which
       VESA_SetBankOptimal uses as the bank size (0x1040 << 10 covers the whole
       framebuffer, so the host's flat screen mapping needs no bank switching);
       BytesPerLine at +0x10 lands in DS:9FF4 and from there in VESA_Modulo. */
        mem16(cpu.es, cpu.di.p.lo.w) = 0x0001; /* ModeAttributes: supported */
        mem8(cpu.es, (uint16_t)(cpu.di.p.lo.w + 2)) = 0x03; /* WinA read+write */
        mem8(cpu.es, (uint16_t)(cpu.di.p.lo.w + 3)) = 0x00; /* WinB absent */
        mem8(cpu.es, (uint16_t)(cpu.di.p.lo.w + 4)) = 0x40; /* WinGranularity KB */
        mem8(cpu.es, (uint16_t)(cpu.di.p.lo.w + 5)) = 0x10; /* WinSize (x 64KB) */
        mem16(cpu.es, (uint16_t)(cpu.di.p.lo.w + 6)) = 0xa000; /* WinASegment */
        mem32(cpu.es, (uint16_t)(cpu.di.p.lo.w + 8)) = 0; /* WinAOffset, WinB attrs */
        mem16(cpu.es, (uint16_t)(cpu.di.p.lo.w + 0x0e)) = 0; /* WinBPhysicalAddress high half */
        /* BytesPerLine must follow the mode in BX. Answering 640 for every mode left
           VESA_Modulo (DS:9FF4) at 640 even after the guest went back to a 320-wide
           mode, so anything that trusts VESA_Modulo sees the wrong stride. */
        {
            const int bpl = VesaPitch(cpu.ebx.p.lo.w);
            mem16(cpu.es, (uint16_t)(cpu.di.p.lo.w + 0x10)) = (uint16_t)(bpl ? bpl : 640);
        }
        mem8(cpu.es, (uint16_t)(cpu.di.p.lo.w + 0x12)) = 0; /* XSize (>255 -> 0) */
        mem8(cpu.es, (uint16_t)(cpu.di.p.lo.w + 0x13)) = 0; /* YSize */
        mem8(cpu.es, (uint16_t)(cpu.di.p.lo.w + 0x14)) = 8; /* bits per pixel */
        mem8(cpu.es, (uint16_t)(cpu.di.p.lo.w + 0x15)) = 1; /* memory pages */
        cpu.eax.p.lo.w = 0x004f;
        return;
    case 0x4f02: /* Set SuperVGA Mode (mode in BX) */
        s_vesa_mode = cpu.ebx.p.lo.w;
        DisplaySetVesa(cpu.ebx.p.lo.w);
        cpu.eax.p.lo.w = 0x004f;
        return;
    case 0x4f05: /* Set Display Start / Bank (DX = bank) */
        cpu.eax.p.lo.w = 0x004f;
        return;
    case 0x4f03: /* Get SuperVGA Mode */
        cpu.eax.p.lo.w = 0x004f;
        cpu.ebx.p.lo.w = s_vesa_mode;
        return;
    case 0x1a00: /* VGA adapter check (INT 10h AX=1A00, "Return Graphics
       Interface Information"). nosym_4585e (startup proc 4984:666B) gates on
       the Intr regs block at DS:AA76 (TP layout: AX@AA76, BX@AA78): continue
       iff AL==0x1A and (BL==8 or BL>0xC); otherwise it writes "WARNING: Color
       VGA adapter is not detected." to Output, waits for a key and Halts(0),
       so the gate must pass. The kernel's own int 10h answer lives outside the
       unpacked image (unknown); BX=0x0008 is the documented VGA-BIOS interface
       code that passes the gate. CX=8 = info block size; no lifted caller
       reads the ES:DI info block. */
        cpu.eax.p.lo.w = 0x001a;
        cpu.ebx.p.lo.w = 0x0008;
        cpu.cx.p.lo.w = 0x0008;
        return;
    default:
        /* Returning success here makes an unimplemented service look like a working
           one, so a missing feature shows up as wrong pixels instead of a message. */
        std::printf("INT 10h AX=%04X unhandled\n", cpu.eax.p.lo.w);
        cpu.eax.p.lo.w = 0x004f;
        return;
    }
}

void int2f() {
    /* 49895: DPMI host present when AX=1687 returns AX=0 and BX bit 0. */
    if (cpu.eax.p.lo.w == 0x1687) {
        cpu.eax.p.lo.w = 0;
        cpu.ebx.p.lo.w = static_cast<uint16_t>(cpu.ebx.p.lo.w | 1);
        cpu.cf = false;
        return;
    }
    /* 49377: XMS present when AX=4300 returns AL=80h; AX=4310 returns ES:BX. */
    if (cpu.eax.p.lo.w == 0x4300) {
        cpu.eax.p.lo.b.l = 0x80;
        cpu.cf = false;
        return;
    }
    if (cpu.eax.p.lo.w == 0x4310) {
        cpu.ebx.p.lo.w = 0x4310;
        cpu.es = 0xF000;
        cpu.cf = false;
        return;
    }
}

void int67() {
    /* EMS absent: 494B3 sets AEAA=0 unless INT 67h AX=DE00 returns AH=0. */
    cpu.eax.p.lo.b.h = 0x80;
}

namespace {
uint8_t *gdt_desc(uint16_t sel) {
    if (g.w_aa8e == 0)
        return nullptr;
    return host_ptr32(g.w_aa8e, sel);
}

uint32_t selector_base(uint16_t sel) {
    ldt_shadow_program_desc(sel);
    if (sel == kDataSeg)
        return kDsegLinear;
    if (sel_base[sel] != kSelNone)
        return sel_base[sel];
    const uint32_t shadowed = ldt_shadow_base(sel);
    if (shadowed != kSelNone)
        return shadowed;
    if (uint8_t *e = gdt_desc(sel)) {
        const uint32_t base = static_cast<uint32_t>(e[2]) |
                              (static_cast<uint32_t>(e[3]) << 8) |
                              (static_cast<uint32_t>(e[4]) << 16) |
                              (static_cast<uint32_t>(e[7]) << 24);
        if (base != 0)
            return base;
    }
    return static_cast<uint32_t>(sel) << 4;
}

struct PmVec {
    uint16_t sel;
    uint32_t off;
};
PmVec pm_vec[256] = {};
}  // namespace

void int31() {
    const uint16_t ax = cpu.eax.p.lo.w;
    cpu.cf = false;
    switch (ax) {
    case 0x0003: /* Get Selector Increment Value */
        cpu.eax.p.lo.w = g.SelectorInc ? g.SelectorInc : 8;
        return;
    case 0x0006: { /* Get Segment Base Address: CX:DX */
        const uint32_t base = selector_base(cpu.ebx.p.lo.w);
        cpu.edx.p.lo.w = static_cast<uint16_t>(base);
        cpu.cx.p.lo.w = static_cast<uint16_t>(base >> 16);
        if (g_seg_linear[cpu.ebx.p.lo.w])
            getadr_note_unit_lin(base);
        return;
    }
    case 0x0008: { /* Set Segment Limit: CX:DX */
        uint8_t *e = gdt_desc(cpu.ebx.p.lo.w);
        if (!e) {
            cpu.cf = true;
            return;
        }
        const uint32_t limit = (static_cast<uint32_t>(cpu.cx.p.lo.w) << 16) | cpu.edx.p.lo.w;
        e[0] = static_cast<uint8_t>(limit);
        e[1] = static_cast<uint8_t>(limit >> 8);
        e[6] = static_cast<uint8_t>((e[6] & 0xF0) | ((limit >> 16) & 0x0F));
        return;
    }
    case 0x0009: { /* Set Descriptor Access Rights: CL */
        uint8_t *e = gdt_desc(cpu.ebx.p.lo.w);
        if (!e) {
            cpu.cf = true;
            return;
        }
        e[5] = cpu.cx.p.lo.b.l;
        return;
    }
    case 0x000C: { /* Set Descriptor: ES:(E)DI -> 8 bytes, BX selector */
        uint8_t *e = gdt_desc(cpu.ebx.p.lo.w);
        uint8_t *src = host_ptr32(cpu.es, cpu.di.p.lo.w);
        if (!e || !src) {
            cpu.cf = true;
            return;
        }
        std::memcpy(e, src, 8);
        seg_record_note(g.w_aa8e, cpu.ebx.p.lo.w);
        setseg_note_desc(g.w_aa8e, cpu.ebx.p.lo.w);
        return;
    }
    case 0x0200: /* Get Real Mode Interrupt Vector: CX:DX */
        cpu.edx.p.lo.w = int_vec[cpu.ebx.p.lo.b.l].off;
        cpu.cx.p.lo.w = int_vec[cpu.ebx.p.lo.b.l].seg;
        return;
    case 0x0201: /* Set Real Mode Interrupt Vector: CX:DX */
        int_vec[cpu.ebx.p.lo.b.l].off = cpu.edx.p.lo.w;
        int_vec[cpu.ebx.p.lo.b.l].seg = cpu.cx.p.lo.w;
        return;
    case 0x0204: /* Get PM Interrupt Vector: CX:EDX */
        cpu.edx.d = pm_vec[cpu.ebx.p.lo.b.l].off;
        cpu.cx.p.lo.w = pm_vec[cpu.ebx.p.lo.b.l].sel;
        return;
    case 0x0205: /* Set PM Interrupt Vector: CX:EDX */
        pm_vec[cpu.ebx.p.lo.b.l].off = cpu.edx.d;
        pm_vec[cpu.ebx.p.lo.b.l].sel = cpu.cx.p.lo.w;
        return;
    case 0x0300: { /* Simulate Real Mode Interrupt: BL=int, ES:DI=RMCS */
        const uint16_t rmcs_es = cpu.es;
        const uint16_t rmcs_di = cpu.di.p.lo.w;
        const uint8_t n = cpu.ebx.p.lo.b.l;
        const Cpu saved = cpu;
        cpu.di.d = mem16(rmcs_es, rmcs_di);
        cpu.si.d = mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x04));
        cpu.bp.d = mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x08));
        cpu.ebx.p.lo.w = mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x10));
        cpu.edx.p.lo.w = mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x14));
        cpu.cx.p.lo.w = mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x18));
        cpu.eax.p.lo.w = mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x1C));
        const uint16_t fl = mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x20));
        cpu.cf = (fl & 0x0001) != 0;
        cpu.zf = (fl & 0x0040) != 0;
        cpu.sf = (fl & 0x0080) != 0;
        cpu.df = (fl & 0x0400) ? -1 : 1;
        cpu.of = (fl & 0x0800) != 0;
        cpu.es = mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x22));
        cpu.ds = mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x24));
        dispatch_int(n);
        mem16(rmcs_es, rmcs_di) = cpu.di.p.lo.w;
        mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x04)) = cpu.si.p.lo.w;
        mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x08)) = cpu.bp.p.lo.w;
        mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x10)) = cpu.ebx.p.lo.w;
        mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x14)) = cpu.edx.p.lo.w;
        mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x18)) = cpu.cx.p.lo.w;
        mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x1C)) = cpu.eax.p.lo.w;
        mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x20)) = flags_word();
        mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x22)) = cpu.es;
        mem16(rmcs_es, static_cast<uint16_t>(rmcs_di + 0x24)) = cpu.ds;
        cpu = saved;
        cpu.cf = false;
        return;
    }
    case 0x0900: /* Get and Disable Virtual Interrupt State */
        cpu.eax.p.lo.b.l = 1;
        return;
    case 0x0901: /* Get and Enable Virtual Interrupt State */
        cpu.eax.p.lo.b.l = 1;
        return;
    default:
        if (cpu.eax.p.lo.b.h == 0x09) {
            /* PopIRQState passes AH=09h with AL = previous state. */
            return;
        }
        std::printf("INT 31h AX=%04X unhandled\n", ax);
        cpu.cf = true;
        return;
    }
}

void dispatch_int(unsigned char n) {
    switch (n) {
    case 0x03: int3();   break;
    case 0x10: int10();  break;
    case 0x21: int21();  break;
    case 0x2f: int2f();  break;
    case 0x31: int31();  break;
    case 0x33: int33();  break;
    case 0x67: int67();  break;
    default:   std::printf("INT %02Xh unhandled\n", n); break;
    }
}

void int33() {
    /* Mouse driver assumed present (host decision): reset (AX=0) returns AX=0xFFFF and 2 buttons. */
    if (cpu.eax.p.lo.w == 0) {
        cpu.eax.p.lo.w = 0xFFFF;
        cpu.ebx.p.lo.w = 2;
    }
}

void int4b() {
    /* Triton PM engine service: AH=0x81 signature, AL=service number.
       OSMode=2 StartDMA (file 0x4D4A7) calls AX=810B and HaltMsgs unless CF
       is clear; StopDMA (file 0x4D619) calls AX=810C. Both then program the
       DMA ports, which the host already models. */
    const uint16_t ax = cpu.eax.p.lo.w;
    if (ax == 0x810B || ax == 0x810C) {
        cpu.cf = false;
        return;
    }
    cpu.cf = true;
}

/* ---- Sound Blaster DSP emulation (ports 0x226/0x22A/0x22C/0x22E) ---------
   The SB_Driver probe (3D18:0602) resets the DSP (out 0x226=1 then 0), waits
   for the 0xAA read-back on 0x22A via the 0x22E bit7 data-ready status, then
   sends command 0xE1 (via 0x22C after the bit7=0 write-ready poll on 0x22C)
   and reads the two version bytes. The mixer (0x224/0x225) and DMA-count
   ports stay on the echo map.

   The version bytes are hardware, not EXE content: the SB_Driver record
   (DS:0xA1DC) is zero-filled in the image, and nosym_3d722 derives +0x0E
   (7 = SB16, 3 = SB Pro, 0 = none) from them while SetMasterVol tests
   +0x0E&1 to choose the gain path (findings.md "title-song gain chain").
   The EXE's own 0x201/0x300/0x400 tests (nosym_3de58:213 etc.) show it
   supports all three classes. Default 0x0302 (SB Pro): +0x0E=3 makes
   SetMasterVol take the mixer branch, and the digitizer keeps the 8-bit
   path (nosym_3e1f7 sends DSP 0x40 with SB_Driver+0x1A below 0x400).
   4.x would additionally need the 16-bit DMA path (DSP 0x42, +0x1C),
   which is not modelled. Override: ITSDEMO_SBDSP=<major>.<minor>. */
namespace {
struct SbDsp {
    uint8_t q[16];
    unsigned head = 0, tail = 0;
    bool reset_pending = false;
    void push(uint8_t v) { if (((tail + 1) & 15) != head) { q[tail] = v; tail = (tail + 1) & 15; } }
    bool empty() const { return head == tail; }
    uint8_t pop() { uint8_t v = q[head]; head = (head + 1) & 15; return v; }
};
SbDsp g_sb;

uint16_t g_sb_dsp_ver = 0x0302;
struct SbDspVerArm {
    SbDspVerArm() {
        const char *e = std::getenv("ITSDEMO_SBDSP");
        if (!e)
            return;
        unsigned hi = (unsigned)std::strtoul(e, nullptr, 10);
        const char *d = std::strchr(e, '.');
        unsigned lo = d ? (unsigned)std::strtoul(d + 1, nullptr, 10) : 0;
        if (hi <= 0xFF && lo <= 0xFF)
            g_sb_dsp_ver = (uint16_t)((hi << 8) | lo);
    }
} g_sb_dsp_ver_arm;

/* 8237 DMA model, SB 8-bit channel 1 (ports 0x00-0x0F). Proven sequence
   (run 7535): wr 0A=05 (unmask ch1), wr 0C (FF reset), wr 0B=59 (mode),
   wr 02=00 x2 (base address), wr 83=00 (page), wr 03=FF,03=1F (count 0x1FFF),
   then the DSP time constant 0x40 (22050 Hz) starts consumption; DMAPos
   polls the count port (0x03) after an FF reset. The DSP decrements the
   count internally, so the count read must fall at the sample rate against
   the virtual clock; the 8K block auto-inits (the PCM buffer at DS:0xAB8A
   is 0x2000 bytes, snd_masm.md). */
struct IsaDma {
    bool ff = false;              /* data flip-flop: false=LSB, true=MSB */
    uint16_t base = 0;            /* ch1 base address (not consumed by the model) */
    uint16_t count = 0;           /* programmed reload count */
    uint8_t page = 0;
    uint8_t tc = 0;               /* DSP time constant */
    bool tc_pending = false;      /* 0x40 command seen, tc value byte next */
    bool running = false;
    /* Consumption clock (U6): the WASAPI device position when a device is
       active, else the g_host_vclk integration (main 3bbf7c7). consumed_base
       freezes the total at stop and carries it across (re)arms and clock
       switches; base_pos/base_vclk are the clock readings at (re)arm. */
    double consumed_base = 0.0;
    bool pos_valid = false;       /* device position was the clock at (re)arm */
    double base_pos = 0.0;
    double last_pos = 0.0;
    double base_vclk = 0.0;
} g_dma1;
}  // namespace

double g_host_vclk = 0.0;
uint16_t g_mixer_write_pos = 0xFFFF;
double g_mixer_total = 0.0;
uint16_t g_mixer_anchor = 0xFFFF;  /* TEMP (audio crackle): DMA position returned to the mixer */
uint16_t g_mixer_bp2 = 0;          /* TEMP (audio crackle): samples the mixer asked to fill */
unsigned long long g_dma_arms = 0; /* TEMP (audio crackle): DMA (re)starts */
uint16_t g_dmapos_self = 0;    /* TEMP (audio crackle): DMAPos probe */
uint16_t g_dmapos_port = 0;
uint16_t g_dmapos_first = 0;
uint16_t g_dmapos_ret = 0;


static double dma_consumed_total(void)
{
    if (!g_dma1.running)
        return g_dma1.consumed_base;   /* stopped DMA: the count freezes */
    const double rate = 1000000.0 / static_cast<double>(256u - g_dma1.tc);
    const double pos = HostDevicePosition();
    const bool have = pos >= 0.0;
    if (have != g_dma1.pos_valid) {
        /* the clock source changed (device opened/closed mid-run): fold the
           live delta of the old source into the base and re-base */
        if (g_dma1.pos_valid) {
            double d = g_dma1.last_pos - g_dma1.base_pos;
            g_dma1.consumed_base += d > 0.0 ? d : 0.0;
        } else {
            double e = g_host_vclk - g_dma1.base_vclk;
            g_dma1.consumed_base += e > 0.0 ? e * rate : 0.0;
        }
        g_dma1.pos_valid = have;
        g_dma1.base_pos = have ? pos : 0.0;
        g_dma1.base_vclk = g_host_vclk;
    }
    double live;
    if (have) {
        g_dma1.last_pos = pos;
        live = pos - g_dma1.base_pos;
    } else {
        double e = g_host_vclk - g_dma1.base_vclk;
        live = e > 0.0 ? e * rate : 0.0;
    }
    return g_dma1.consumed_base + (live > 0.0 ? live : 0.0);
}

double isa_dma_consumed(void) { return dma_consumed_total(); }
bool isa_dma_running(void) { return g_dma1.running; }
unsigned isa_dma_block(void) { return static_cast<unsigned>(g_dma1.count) + 1u; }
unsigned isa_dma_count(void) { return g_dma1.count; }
double isa_dma_rate(void)
{
    return 1000000.0 / static_cast<double>(256u - g_dma1.tc);
}

static void dma1_arm(void)
{
    ++g_dma_arms;   /* TEMP (audio crackle) */
    const double pos = HostDevicePosition();
    g_dma1.pos_valid = pos >= 0.0;
    g_dma1.base_pos = g_dma1.pos_valid ? pos : 0.0;
    g_dma1.base_vclk = g_host_vclk;
    g_dma1.running = true;
}
static void dma1_stop(void)
{
    if (g_dma1.running)
        g_dma1.consumed_base = dma_consumed_total();
    g_dma1.running = false;
}

bool isa_dma_in(uint16_t port, uint8_t *out)
{
    switch (port) {
    case 0x03: {                               /* ch1 count (current) */
        uint16_t c = g_dma1.count;
        if (g_dma1.running) {
            uint32_t block = static_cast<uint32_t>(g_dma1.count) + 1u;
            uint32_t pos = static_cast<uint32_t>(std::fmod(dma_consumed_total(),
                                                           static_cast<double>(block)));
            c = static_cast<uint16_t>(g_dma1.count - pos);
        }
        *out = g_dma1.ff ? static_cast<uint8_t>(c >> 8) : static_cast<uint8_t>(c & 0xFF);
        g_dma1.ff = !g_dma1.ff;
        return true;
    }
    case 0x08: case 0x09: case 0x0b: case 0x0c:
    case 0x0d: case 0x0e:                      /* status/word/mask read: echo */
        *out = g_port_map[port];
        return true;
    default:
        return false;
    }
}

bool isa_dma_out(uint16_t port, uint8_t v)
{
    switch (port) {
    case 0x0a:                                 /* mask register write */
        g_port_map[port] = v;
        if ((v & 0x03) == 1) {                 /* ch1 select */
            if (v & 0x04) {                    /* set mask: stop */
                dma1_stop();
            } else {                           /* clear mask: (re)start */
                dma1_arm();
            }
        }
        return true;
    case 0x0b:                                 /* mode register write */
        g_port_map[port] = v;
        return true;
    case 0x0c:                                 /* clear FF */
        g_dma1.ff = false;
        return true;
    case 0x0d:                                 /* master clear */
        g_dma1.ff = false;
        dma1_stop();
        g_port_map[port] = v;
        return true;
    case 0x02:                                 /* ch1 base address */
        if (!g_dma1.ff) g_dma1.base = v; else g_dma1.base = (uint16_t)((v << 8) | (g_dma1.base & 0xFF));
        g_dma1.ff = !g_dma1.ff;
        return true;
    case 0x03:                                 /* ch1 write count */
        if (!g_dma1.ff) g_dma1.count = (uint16_t)((g_dma1.count & 0xFF00) | v);
        else g_dma1.count = (uint16_t)((g_dma1.count & 0x00FF) | (v << 8));
        g_dma1.ff = !g_dma1.ff;
        return true;
    case 0x83:                                 /* ch1 page */
        g_dma1.page = v;
        g_port_map[port] = v;
        return true;
    default:
        return false;
    }
}

bool sb_dsp_in(uint16_t port, uint8_t *out)
{
    switch (port) {
    case 0x226: *out = 0x00; return true;
    case 0x22a: *out = g_sb.empty() ? 0x00 : g_sb.pop(); return true;
    case 0x22c: *out = 0x00; return true;   /* write buffer always ready */
    case 0x22e: *out = g_sb.empty() ? 0x00 : 0x80; return true;
    default: return false;
    }
}

bool sb_dsp_out(uint16_t port, uint8_t v)
{
    if (port == 0x226) {                    /* DSP reset line */
        if (v & 1) {
            g_sb.reset_pending = true;
        } else if (g_sb.reset_pending) {
            g_sb.reset_pending = false;
            g_sb.head = g_sb.tail = 0;
            g_sb.push(0xAA);                /* reset ack */
        }
        return true;
    }
    if (port == 0x22c) {                    /* DSP command write */
        if (g_dma1.tc_pending) {            /* time constant value byte */
            g_dma1.tc_pending = false;
            g_dma1.tc = v;
        } else if (v == 0x40) {                 /* set time constant; next byte = tc.
               0x48 (SB16 auto-init enable) and its 0xFF/0x90 operands are sent by
               nosym_3de58 after the tc command and must NOT arm the value byte
               (run 7516 trace: 40 E1 D1 48 FF FF 90). */
            g_dma1.tc_pending = true;
        } else if (v == 0x14 || v == 0x15) {    /* 8-bit DMA start: 2 length bytes follow */
            dma1_arm();
        } else if (v == 0xE1) {
            g_sb.push(g_sb_dsp_ver >> 8); g_sb.push(g_sb_dsp_ver & 0xff);
        }
        return true;
    }
    return false;
}

void int3() {
    /* INT 3 / lifter trap. The 16-bit lifter (decompile_range.py) emits int3() at
       the EXE's own `int3` debug-break sites (register-poison blocks, e.g.
       Intersectline/nosym_283ca) and as a trap for branches past a proven jump
       table or an unmodelled patch byte. The EXE's INT3 handler is unproven, and
       every lifted call site falls through past int3() to the next label, so the
       host reports the hit (bounded) and continues, preserving control flow. */
    static int s_int3 = 0;
    if (s_int3 < 20)
        std::fprintf(stderr, "INT3 hit #%d cs=%04X ds=%04X es=%04X sp=%04X bp=%04X ax=%04X bx=%04X cx=%04X dx=%04X\n",
                     s_int3,
                     static_cast<unsigned>(cpu.cs), static_cast<unsigned>(cpu.ds),
                     static_cast<unsigned>(cpu.es), static_cast<unsigned>(cpu.sp),
                     static_cast<unsigned>(cpu.bp.p.lo.w),
                     static_cast<unsigned>(l_ax), static_cast<unsigned>(l_bx),
                     static_cast<unsigned>(l_cx), static_cast<unsigned>(l_dx));
    if (s_int3 == 20)
        std::fprintf(stderr, "INT3: further hits suppressed\n");
    ++s_int3;
}

namespace {
struct DsInit {
    DsInit() {
        cpu.ds = kDataSeg;
        cpu.df = 1;
    }
} ds_init;
}

