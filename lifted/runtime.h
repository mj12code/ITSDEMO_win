#pragma once

#include <stdint.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <intrin.h>
#include "global.h"

/* TEMP trace: set by the host when D1_STAGE.HDO opens (host_impl.cpp). */
extern bool g_temp_enter_trace;
extern int g_temp_br_trace; /* TEMP */
extern int g_temp_stage_entered; /* TEMP: set once the CharacterDemo1 3D loop has run a frame */

/* TEMP: number of WALL_320 dispatch-table calls made so far. */
extern int g_wall320_calls;
/* TEMP: the module of the innermost .32 far call, and how many of them aborted on
   a divide-by-zero #DE (see call_far32_mem). */
extern const char *g_w32_last;
extern int g_w32_de;
/* TEMP: the most recent .32 far dispatch, so a stack drift can be attributed. */
extern unsigned g_w32_last_ip;
extern unsigned g_w32_last_slot;
extern unsigned g_w32_last_sp_before;
extern unsigned g_w32_last_sp_after;
extern int g_w32_last_de;
/* TEMP: DrawObjects path counts, printed from HostSetPage. */
extern unsigned g_do_calls;
extern unsigned g_do_gated;
extern unsigned g_do_ssr, g_do_vsr, g_do_skip;
extern unsigned g_do_ssr_cull, g_do_ssr_plot;
extern unsigned g_do_vsr_cull, g_do_vsr_plot;
extern unsigned g_do_vrspr;
extern unsigned g_do_vrspr_ip;

/* WALL_320 module-ds limit guard.  Triton's SetSeg gives the module a byte-granular
 * window (base DSEG+0x3AE0, limit 0x2E03); the real CPU faults on any access past
 * it, but the alias branch in host_ptr32 below maps those accesses straight into
 * the host DataSeg, which is how the EF6 fill of an off-screen wall (X=0x9650
 * reads ds:[0x12F1C], writes ds:[0x6FB0]) lands on g+0xAA90 and corrupts w_aa8e.
 * call_far32_mem arms the guard around a .32 module call; host_ptr32 then sends
 * past-limit accesses to a zeroed scratch page instead.  (Abandoning the call on
 * a synthetic fault was tried first: the lifted WALL_320 leaves the caller's
 * stack mid-frame, which drifted sp and looped the portal walk forever.)
 * Without the guard the cascade is fatal: the trashed table makes the module's
 * own selector slots read back as garbage, and the run dies in arena_oob with
 * HostHalt code 160 shortly after the first page flip. */
extern uint16_t g_w32_guard_sel;   /* 0xFFFF = disarmed */
extern uint32_t g_w32_guard_limit; /* byte-granular; 0xFFFFFFFF = disarmed */
void w32_note_oob(uint32_t off);
/* Past-limit module-ds access: the WALL_320 ds descriptor is byte-granular with
 * limit 0x2E03 (bytes 03 2E .., G=0), so the real CPU faults on any access past
 * it.  Triton brackets each rasterizer dispatch with a #DE handler
 * (g.ZeroDivideException 0/1, DS:1BD7), so the fault abandons the draw op and the
 * wall is simply not drawn.  Raise a synthetic fault that call_far32_mem's SEH
 * handler catches and unwinds like a #DE (cpu.sp = sp_before + 0xE). */
[[noreturn]] void w32_fault(uint32_t off);
#define W32_LIMIT_FAULT_CODE 0xE0000320u

/* TEMP: byte watchpoint on a host address range; temp_watch_hit() logs value + native stack. */
extern uint8_t *g_temp_watch;
extern int g_temp_watch_len;
/* TEMP: a second slot that no unit may re-arm. SetSeg re-arms g_temp_watch for its
   own DS:AA8E watch, and the WALL_320 module calls SetSeg inside a dispatch, so a
   single slot goes blind exactly while the module runs. */
extern uint8_t *g_temp_watch2;
extern int g_temp_watch2_len;
/* TEMP: third slot: the .32 module loader arms it on the module header's data-selector
   word (image+0xC4). No other unit may re-arm it. */
extern uint8_t *g_temp_watch3;
extern int g_temp_watch3_len;
/* TEMP: fourth slot: the Ray floor renderer's tile/page-selector table
   (DS:0x2FBC = AEF0, entries AEF0:0x20..0x21F). 208 of its 256 slots hold one
   selector whose block is 16 KB of zeros, and the renderer samples a null slot
   for 87% of its spans, so the floor is mostly black. Arm it to see who writes
   the table and when. */
extern uint8_t *g_temp_watch4;
extern int g_temp_watch4_len;
extern int g_temp_watch4_arm;  /* TEMP: set from ITSDEMO_TBLWATCH at static init */
/* TEMP: fifth slot: the Ray per-row chain-head table (EXE DATA 0x5600, 0x9A4 words
   of 0xffff). DrawCeilingAndFloor walks it and nosym_29104 reads each head, but a
   scan of the whole image finds only the init (VRWD_InitTables) and those two reads
   -- no writer. Only 127 ceiling records are dispatched per frame against 3000 floor
   records, so the ceiling is never drawn. Arm it to find who was supposed to link
   records into the rows. */
extern uint8_t *g_temp_watch5;
extern int g_temp_watch5_len;
/* TEMP: sixth slot: the VRFLR320 module DS sine-index word at +0x74 (see runtime.cpp). */
extern uint8_t *g_temp_watch6;
extern int g_temp_watch6_len;
/* TEMP: eighth slot: the WALL_320 plane-record block page holding the first record
   read by 14A0 (gs = module DS:[0xE]). 14A0 reads id at +0x1A, flag 0x8000 at +0x18,
   vertex pointers at +0x0A..0x14, but no lifted code writes these records; arm it
   from the first 14A0 call (ITSDEMO_PLANEWATCH) to find the per-frame builder. */
extern uint8_t *g_temp_watch8;
extern int g_temp_watch8_len;
/* TEMP: the Ray renderer's destination buffer (module ES base), recorded by the
   4C40 probe so PageFlip can dump it beside the framebuffer and the two can be
   matched row by row. */
extern uint8_t *g_ray_target_base;
extern int g_ray_target_rows;

/* TEMP: the 320x168 scene copy (nosym_2ee79) snapshots a per-row checksum of its
   source and destination rows at copy time. PageFlip re-reads the same rows at the
   frame marker and prints the diff, which separates "the copy was wrong" from
   "the source changed after the copy" from "the display buffer was written again". */
extern uint32_t g_copy_src_ck[200];
extern uint32_t g_copy_dst_ck[200];
extern uint8_t *g_copy_src_row0;   /* source row 0 of the last scene copy */
extern uint8_t *g_copy_dst_row0;   /* destination row 0 of the last scene copy */
extern uint32_t g_copy_pitch;
extern unsigned g_copy_n;          /* scene copies seen */
void temp_copydiff_report(void);

void temp_watch_hit(uint8_t *p, int size, unsigned long long v, uint16_t aseg, uint32_t aoff);
inline bool temp_watch_overlap(uint8_t *p, int size) {
    if (g_temp_watch && p < g_temp_watch + g_temp_watch_len && p + size > g_temp_watch)
        return true;
    if (g_temp_watch2 && p < g_temp_watch2 + g_temp_watch2_len && p + size > g_temp_watch2)
        return true;
    if (g_temp_watch3 && p < g_temp_watch3 + g_temp_watch3_len && p + size > g_temp_watch3)
        return true;
    if (g_temp_watch4 && p < g_temp_watch4 + g_temp_watch4_len && p + size > g_temp_watch4)
        return true;
    if (g_temp_watch5 && p < g_temp_watch5 + g_temp_watch5_len && p + size > g_temp_watch5)
        return true;
    if (g_temp_watch6 && p < g_temp_watch6 + g_temp_watch6_len && p + size > g_temp_watch6)
        return true;
    return g_temp_watch8 && p < g_temp_watch8 + g_temp_watch8_len && p + size > g_temp_watch8;
}
/* TEMP: the raw copy sites (memcpy/memset through host pointers) bypass the Mem*
   setters, so they call this instead. */
void temp_watch_block(const void *dst, size_t n, const char *why);

/* Which segment handles the program actually created. SetSeg / SetSegLenType write a
   record in the Triton segment table at DS:AA8E (record = table + (handle & 0xFFF8)),
   and only those handles may be resolved through that table. Triton also uses
   paragraph-style segment values (WALL_320's stack is 0x62ED, i.e. linear 0x62ED0),
   whose table slots hold unrelated bytes: reading them as records decoded a bogus
   DSEG alias and the module's stack writes landed on DS:AA8E itself. */
extern uint8_t g_seg_record[0x10000];
void seg_record_note(uint16_t seg, uint32_t off);

/* TEMP (perf measurement): ITSDEMO_NOWATCH=1 skips the per-write TEMP check chain
   and seg_record_note in Mem8/16/32::operator=. Default 0 = checks on. */
extern int g_no_watch;

/* TEMP: budgeted trace printf. Lines whose format starts with "TEMP" stop being
   emitted after a global budget, so a long free-run cannot grow a multi-GB log.
   TRACE/STUB lines (no "TEMP" prefix) are never gated. */
int temp_printf(const char *fmt, ...);
void temp_backtrace(unsigned skip, unsigned frames); /* TEMP */

/* TEMP: selector-granular write watch (immune to SetSeg re-arming the address
   watch). Logs the first writes into a room record so we can find its builder. */
extern uint16_t g_rec_watch_sel; /* 0 = off */
extern int g_rec_watch_budget;
extern uint32_t g_rec_watch_lo, g_rec_watch_hi; /* TEMP: offset window (ITSDEMO_RECWOFF=lo-hi) */
/* TEMP: value watch (ITSDEMO_RECWVAL=v1[,v2,...], ITSDEMO_RECWBUDGET caps the prints). */
extern unsigned g_val_watch[4];
extern int g_val_watch_n;
extern int g_val_watch_budget;
inline void rec_watch_note(uint16_t seg, uint32_t off32, unsigned long long v, int n) {
    if (g_rec_watch_sel && seg == g_rec_watch_sel && off32 >= g_rec_watch_lo &&
        off32 <= g_rec_watch_hi && g_rec_watch_budget > 0) {
        --g_rec_watch_budget;
        temp_printf("  RECWR sel=%04X off=%03X n=%d v=%08llX\n", seg, off32, n, v);
        temp_backtrace(1, 12);
    }
    /* TEMP: value-triggered watch (ITSDEMO_RECWVAL=0x3303[,0xFC90]) - finds the
       writer of a known payload regardless of which selector alias was used. */
    if (g_val_watch_n && g_val_watch_budget > 0) {
        for (int i = 0; i < g_val_watch_n; ++i) {
            const unsigned long long w = g_val_watch[i];
            bool hit = w == (v & 0xFFFFFFFFull);
            /* TEMP: also match a watched 16-bit value inside a dword store. */
            if (!hit && n == 4)
                hit = w == (v & 0xFFFFull) || w == ((v >> 16) & 0xFFFFull);
            if (!hit)
                continue;
            if (--g_val_watch_budget <= 0) { g_val_watch_budget = 0; break; }
            temp_printf("  VALWR sel=%04X off=%05X n=%d v=%08llX\n", seg, off32, n, v);
            temp_backtrace(1, 12);
            break;
        }
    }
}

/* Empty so a far callee still compiles as a plain function. */
#define FAR

/* Runtime DATA segment: catalog 4FAC plus load segment 0x0810. */
static const uint16_t kDataSeg = 0x57BC;

/* Its linear address in the real machine (plain paragraph decode; it is one of
   kProgSegs, so ldt_shadow_base skips it).  SetSeg can hand out aliases into it:
   WALL_320's ds block is GetAdr(DSEG)+0x3AE0 with limit 0x2E03, i.e. the G area. */
static const uint32_t kDsegLinear = static_cast<uint32_t>(kDataSeg) << 4;

/* The segments the DPMI bootstrap gave the program itself: CS=0810, Triton
   runtime 55B0, DS=57BC, SS=62ED. Their bytes live in the arena at seg<<4.
   GoProtected's glue writes descriptors for them into the Triton GDT image so
   the game's own GetSegAdr resolves them, but host_ptr32 must keep the plain
   arena decode, so ldt_shadow_base skips these selectors. */
extern const uint16_t kProgSegs[4];

/* Initial SS:SP is unknown. Zero keeps push and enter inside the arena. */
union Reg16 {
    uint16_t w;
    struct {
        uint8_t l;
        uint8_t h;
    } b;
};

/* eax, ebx, and edx are the 32-bit registers. ax, bx, and dx are their low words, so they share storage. */
struct Reg32 {
    union {
        uint32_t d;
        struct {
            Reg16 lo;
            uint16_t hi;
        } p;
    };
};

struct Cpu {
    Reg32 eax, edx;
    Reg32 ebx;
    Reg32 cx;
    Reg32 si, di, bp;
    uint16_t sp;
    uint16_t ds, es, cs, ss, fs, gs;
    uint8_t cf, zf, sf, of;
    int16_t df;
    uint16_t fl_upper; /* FLAGS bits 12-15; 4DAB1 writes Test8086 from these */
    uint8_t ac;        /* EFLAGS bit 18; 4D69C toggles it with pushfd/popfd */
};

extern Cpu cpu;
extern uint16_t tmp;
extern uint16_t tmp2;
extern uint32_t tmp32;   /* the swap temp for 32-bit xchg (tmp is 16-bit and truncates) */
extern uint8_t arena[];

/* Heap blocks live here instead of in arena; see host_ptr32. */
extern uint8_t far_arena[];
extern volatile unsigned g_setpage_watch;  /* TEMP: bumped by HostSetPage */
extern uint32_t sel_base[];  /* selector -> far_arena base, kSelNone when unused */
constexpr uint32_t kSelNone = 0xFFFFFFFFu;
constexpr uint32_t kFarArenaSize = 16u << 20;
constexpr uint32_t kArenaSize = 0x110000u;

void far_oob(uint16_t seg, uint32_t off, uint32_t base);
void arena_oob(uint16_t seg, uint32_t off);

/* TEMP: is anything at all writing the video buffer? The 3D modules reach it through
   the flat video selector (GDT entry 6 / 0x0030 -> far_arena+0x420000), so count every
   Mem* store that lands in that window and name the first few writers. */
extern uint32_t g_vram_writes;
extern uint32_t g_vram_lo, g_vram_hi;   /* TEMP: dirty byte range since the last report */
void vram_note(uint8_t *p, int size, unsigned long long v);
constexpr uint32_t kVramOff = 0x420000;
constexpr uint32_t kVramSize = 0x4C000;   /* 640x480 = 0x4B000 */

/* The guest's GraphMode selects the screen geometry. InitGraphMode (file 0x668)
   writes the pitch for the mode from its own branch (g.Modulo, DS:0xF34) and the
   pixel size from the word tables at DS:0xF42/DS:0xF52; see develop/analysis/screen_modes.txt.
   The video window (selector 0x0030 -> far_arena+0x420000) always starts at byte 0,
   so how many bytes a frame occupies is the mode's business: GraphMode 3 is the
   320x200x8 page the CharacterDemo1 3D engine paints (Int10(0x13), Modulo 0x140),
   GraphMode 4 the 640x480 page the LBM logo and menus use (VESA 0x101). Reading the
   window at the wrong width folds each 320-wide image row into the next and turns
   the picture into vertical stripes. */
struct ScreenMode {
    int width;
    int height;
    int pitch;
    double refresh_hz; /* retrace seam rate; 0 = unproven, host keeps the 70 Hz default */
    const char *how;
};
const ScreenMode *ScreenModeForGraphMode(uint16_t graph_mode);

/* The geometry the video window really holds. GraphMode alone is not enough: the
   guest switches the real display with VESA_SetMode(0x0101) (640x480) for the logo
   and presentation screens without touching g.GraphMode, which only InitGraphMode
   writes. Reading a 640x480 frame as 320x200 folds every row into the next, which
   is what the "sandstorm" dumps were. Both setters below update this, so the
   presenter and every dump follow the mode the guest actually set. */
struct DisplayMode {
    int width;
    int height;
    int pitch;
    double refresh_hz; /* panel rate the retrace seam waits at (findings.md "Clock provenance") */
    const char *src;
};
extern DisplayMode g_display;
void DisplaySetGraphMode(unsigned short graph_mode); /* InitGraphMode */
void DisplaySetVesa(unsigned short mode_bx);         /* VESA_SetMode / INT 10h AX=4F02 */
int VesaPitch(unsigned short mode_bx);               /* mode-info BytesPerLine, 0 unknown */
inline const ScreenMode &VideoMode()
{
    static ScreenMode s_mode;
    s_mode.width = g_display.width;
    s_mode.height = g_display.height;
    s_mode.pitch = g_display.pitch;
    s_mode.refresh_hz = g_display.refresh_hz;
    s_mode.how = g_display.src;
    return s_mode;
}
/* TEMP: write the video window (far_arena+kVramOff) as an 8-bit BMP with the guest
   CurrPal. The geometry is a parameter because the presentation screen is 640x480
   while the dump site may already be in another mode. */
void temp_dump_fb_geom(const char *path, int w, int h, int pitch);
void temp_dump_fb_at(const char *path, uint32_t fb_off, int w, int h, int pitch);
void temp_dump_mem_bmp(const char *path, const uint8_t *fb, int w, int h, int pitch);
void temp_dump_far(const char *path, uint32_t off, uint32_t size);
/* TEMP: is this dump path wanted? tmp\scn_*.bmp / tmp\cover_*.bmp always are;
   anything else needs its stem in ITSDEMO_DUMP ("*" = all). See PageFlip.cpp. */
bool temp_want(const char *path);
/* TEMP: total RotateRoom calls so far; PageFlip dumps the video buffer when it
   crosses ITSDEMO_ROTBMP so the picture at that face can be inspected. */
extern int g_rot_count;
/* TEMP: record the guest CurrPal whenever FadePal moves it. Keeps the brightest
   palette of the latest content fade-in (frozen while the sum falls, skips
   all-black and all-0x3F fade sources), so a dump taken after a fade-out can
   still colour the frame with the palette it was shown with. The presentation
   loads a second, grayscale palette for the logo card after the text phase, so
   a palette captured at an earlier dump is wrong. src_sum/src_bytes describe
   the fade target; pass ~0u/0 when there is no fade context. */
void note_visible_palette(unsigned src_sum, unsigned src_bytes);
inline void vram_check(uint8_t *p, int size, unsigned long long v) {
    if (p >= far_arena + kVramOff && p < far_arena + (kVramOff + kVramSize))
        vram_note(p, size, v);
}

/* TEMP: aggregate every offscreen->display copy rectangle (nosym_2ee79) for the run so
  far. The 3D scene reaches the page only through that copy, so the rectangle list says
  which rows of the frame the engine delivers and which buffer each one went to. */
struct CopyStat {
   uint32_t edi, ebx, edx;
   uint16_t es;
   uint32_t n;
};
void copy_stat_note(uint32_t edi, uint32_t ebx, uint32_t edx, uint16_t es);
void copy_stat_dump(const char *tag);

/* TEMP: while a .32 rasterizer call is active, record the whole far_arena byte range it
   touches. The 32-bit scene may render into an offscreen page rather than the video window,
   and the range says which buffer that is. Also record which segment each write went
   through, because the module's es/gs come out of its (zero-filled) data block. */
extern bool g_far_on;
extern uint8_t *g_far_lo, *g_far_hi;
extern uint32_t g_far_writes;
extern uint32_t g_far_hist[256];  /* TEMP: writes per 64 KB far_arena block */
struct FarSegStat {
    uint16_t sel;
    uint32_t n;
    uint32_t lo, hi;      /* offset range seen through this selector */
    uint32_t arena;       /* the selector's resolved base (kSelNone if unmapped) */
};
constexpr int kFarSegMax = 24;
extern FarSegStat g_far_segs[kFarSegMax];
extern int g_nfar_segs;

/* TEMP: histogram which rows of the 3D render target each .32 rasterizer entry paints.
   The scene collapses below a row that moves per frame, so the question is whether the
   lower rows are never written or written and then overwritten. */
constexpr int kRowHistRows = 200;
constexpr int kRowHistKeys = 24;
struct RowHistKey {
    char name[16];
    unsigned ip;
    uint32_t n;
    uint32_t rows[kRowHistRows];
    uint32_t vhist[256];   /* TEMP: the byte values written into the target */
    uint32_t bad;          /* TEMP: writes whose index is in g_vrband */
};
/* TEMP: ITSDEMO_VRBAND=<lo>-<hi>[,...] flags palette indices; rowhist counts who
   writes them and PATCHMAPBAD shows the surviving owner. */
extern uint8_t g_vrband[256];
extern bool g_rowhist_on;
extern uint8_t *g_rowhist_lo;   /* render-target base in far_arena */
extern unsigned g_rowhist_pitch;
extern RowHistKey g_rowhist[kRowHistKeys];
extern int g_nrowhist;
extern uint32_t g_rowhist_total; /* cumulative notes since boot */
void rowhist_note(const uint8_t *p, uint32_t val, int size);
void rowhist_dump(const char *tag);

/* TEMP: who paints the bright blob in the middle-left of the scene? Counts the writes
   whose byte value is one of the bright indices the blob is made of (g_patch_val below),
   keyed by the rasterizer entry that made the write. */
constexpr int kPatchKeys = 24;
struct PatchKey {
    char name[16];
    unsigned ip;
    uint32_t n;
    uint32_t vhist[256];
};
extern bool g_patch_on;
extern uint8_t g_patch_val[256];   /* 1 = this index is interesting */
extern PatchKey g_patch[kPatchKeys];
extern int g_npatch;
void patch_note(uint32_t val, int size);
void patch_dump(const char *tag);

/* TEMP: per-pixel owner map of the render target: which rowhist key wrote each pixel
   last. Dumped as ASCII art over a rect so a bright blob can be matched to its owner. */
extern bool g_patchmap_on;
extern uint8_t g_patchmap[];       /* [kRowHistRows * pitch] */
extern uint8_t g_patchmap_bad[];   /* same size; owner of the last flagged-index write */
extern unsigned g_patchmap_r0, g_patchmap_r1, g_patchmap_x0, g_patchmap_x1;
void patchmap_dump(const char *tag);
void patchmap_reset(void);
/* TEMP: the same owner map as a BMP (0 = nothing wrote this pixel this frame). */
void patchmap_owner_bmp(const char *path);
/* TEMP: when 1, the last-writer map is reset at the 320x168 scene copy instead of
   at PageFlip.  The scene copy is the frame boundary of the offscreen scene buffer,
   and PageFlip happens between the renderers and the copy, so resetting there leaves
   the map empty at the copy. */
extern int g_patchmap_copyreset;

/* TEMP: cylinder-map renderer reachability counters (see runtime.cpp). */
extern uint64_t g_cfwalk[4];
extern uint64_t g_cyl2979c[4];
extern uint64_t g_cylrem[3];
extern uint64_t g_brcnt[16];   /* TEMP: nosym_29104 far-slot dispatch counts */
extern uint32_t g_scnframe;    /* TEMP: 320x168 commit counter */
extern uint32_t g_planeid[0x80]; /* TEMP: C/F record plane-id histogram (+0x08 word) */
extern uint64_t g_dcfemit[2];    /* TEMP: WALL_320_DC9 / E23 emitted-record counts */
extern uint64_t g_dcfail[2];     /* TEMP: arena-full bail counts */
extern uint32_t g_dcfarena;      /* TEMP: high-water of the module [0x2B84] pointer */
void temp_dcfemit_probe(const char *tag, uint32_t eax, uint32_t ecx, uint32_t esi,
                        uint32_t rec);

/* TEMP diagnostic: keep only one VRFLR320 renderer's writes to the 320x200 render
   target and drop every other writer's, so the floor (or the ceiling) can be seen
   on its own.  ITSDEMO_ONLYVR=<lo>-<hi> is the module-relative offset range
   (hex) that is allowed; the host sets g_onlyvr_base to the target base. */
extern unsigned g_onlyvr_lo, g_onlyvr_hi;
extern uint8_t *g_onlyvr_base;
inline bool onlyvr_veto(const uint8_t *p)
{
    if (g_onlyvr_lo >= g_onlyvr_hi || !g_onlyvr_base)
        return false;
    if (p < g_onlyvr_base || p >= g_onlyvr_base + 200u * 320u)
        return false;
    if (g_w32_last && std::strcmp(g_w32_last, "VRFLR320") == 0 &&
        g_w32_last_ip >= g_onlyvr_lo && g_w32_last_ip < g_onlyvr_hi)
        return false;
    return true;
}

/* TEMP: census of every .32 rasterizer dispatch in the same window as the row
   histogram. The floor renderer barely runs, so the table has to say which
   renderer entries the scene loop actually dispatches per frame. */
constexpr int kDispHistKeys = 48;
struct DispHistKey {
    char name[16];
    unsigned ip;
    uint32_t n;
    uint32_t de;
};
extern DispHistKey g_disp_hist[kDispHistKeys];
extern int g_ndisp_hist;
void disp_hist_note(const char *name, unsigned ip, int de);
void disp_hist_dump(const char *tag);

inline void far_check(uint8_t *p, int size, uint16_t seg, uint32_t off, uint32_t val = 0) {
    if (!g_far_on)
        return;
    if (g_rowhist_on)
        rowhist_note(p, val, size);
    if (p >= far_arena && p < far_arena + kFarArenaSize) {
        ++g_far_writes;
        ++g_far_hist[static_cast<unsigned>(p - far_arena) >> 16];
        if (p < g_far_lo) g_far_lo = p;
        if (p + size > g_far_hi) g_far_hi = p + size;
    }
    int i = 0;
    for (; i < g_nfar_segs; ++i)
        if (g_far_segs[i].sel == seg)
            break;
    if (i == g_nfar_segs) {
        if (i == kFarSegMax)
            return;
        g_far_segs[i].sel = seg;
        g_far_segs[i].n = 0;
        g_far_segs[i].lo = 0xFFFFFFFFu;
        g_far_segs[i].hi = 0;
        g_far_segs[i].arena = sel_base[seg];
        ++g_nfar_segs;
    }
    ++g_far_segs[i].n;
    if (off < g_far_segs[i].lo) g_far_segs[i].lo = off;
    if (off + size > g_far_segs[i].hi) g_far_segs[i].hi = off + size;
}

/* PMVMM window segments. Triton's GetNewSeg (unpacked 0x48FBC) hands out segment
   handles from the pool bitmap at DS:ABCE: handle = SelectorInc * block + [DS:AA74]
   (SelectorInc = 8 in Triton mode, 0x800 blocks). The chunk's linear base lives in
   the LDT block whose selector is at DS:AA8E, 8 bytes per handle at byte offset
   (handle & 0xFFF8); GetAdr decodes base = entry[2] | entry[4]<<16 | entry[7]<<24.
   A not-present entry (entry[5] bit 0 clear) faults: the runtime calls the handler
   InitSegmentNotPresentHandler recorded at DS:1F68/1F6A (VMMHandler), which maps the
   page into the VMM heap and rewrites the entry. See develop/analysis/platform_api.md and
   develop/analysis/map/tva_9.md. */
constexpr uint16_t kVmmWinFirst = 0x6A00;   /* [DS:AA74], set by the Triton init glue */
constexpr uint16_t kVmmWinLast = 0xA9FF;    /* kVmmWinFirst + 0x4000 - 1 */
constexpr uint32_t kVmmLdtSize = 0x10000;  /* LDT block bytes; entry at handle & 0xFFF8 */

uint8_t *vmm_window_ptr(uint16_t seg, uint32_t off);
uint8_t *vmm_block_ptr(uint16_t seg, uint32_t off);
void vmm_fault(uint16_t seg);
uint32_t ldt_shadow_base(uint16_t seg);
bool ldt_shadow_dseg_alias(uint16_t seg, uint32_t &rel);

/* An LDT-shadow entry normally holds a far_arena OFFSET (GoProtected seeds the heap
   bookkeeping that way). The program's OWN unit segments are different: their bytes are
   in the arena at seg<<4, so GetAdr on one of them yields a GUEST-LINEAR address, and a
   handle SetSeg builds from that result carries a guest-linear base (the trig handles
   6A00/6A08: GetAdr(4984, 0x4d6c/0x4f6c) -> 0x4e5ac/0x4e7ac). g_seg_linear[handle]
   marks the second kind; the value alone cannot tell the two apart, because the PMVMM
   window range (far_arena 0x20000..0x420000) overlaps the image's linear range
   (0x8100..0x69100). */
extern uint8_t g_seg_linear[0x10000];
extern uint32_t g_image_end;  /* guest-linear byte just past the loaded image */
constexpr uint32_t kImageLinearBase = 0x8100u;

/* Stand-in for the GDT entry the Triton bootstrap writes for every loaded unit: if a
   segment inside the image has no entry yet, write base = seg<<4 and mark the slot
   guest-linear. GetAdr indexes the table by the RAW selector, so the entry goes at the
   raw offset. kProgSegs entries are left alone; their existing special cases (the arena
   paragraph decode and the DSEG alias) stay. */
void ldt_shadow_program_desc(uint16_t seg);
/* GetAdr records the guest-linear value it returned for a marked slot and SetSeg labels
   the descriptor it writes when its base is exactly that value. A far_arena heap base
   is above the image end and a PMVMM page base is 0x4000-aligned, while a unit base is
   seg<<4 plus a unit offset, so the two cannot collide. */
void getadr_note_unit_lin(uint32_t lin);
void setseg_note_desc(uint16_t ldt_sel, uint16_t slot);

/* Every lifted unit has its own runtime CS (catalog segment + LOAD_SEG 0x0810), and lifted
   code reads CS-relative operands through l_cs (string constants, jump tables, mem*(l_cs,
   disp)). cpu.cs is a single global, so a lifted function must set it to its own unit's
   segment for its whole body and restore the caller's value on the way out. The segment is
   the runtime XXXX: value in the file's header comment. */
/* TEMP: the segment-table selector at DS:AA8E changes from AB08 to 2080 with no
   write through the Mem* setters, so the write comes from host code. Check it at
   every lifted-unit exit and dump the native stack of the unit that let it change. */
void temp_aa8e_check(uint16_t unit_cs, bool entry = false);

struct CsGuard {
    uint16_t saved;
    explicit CsGuard(uint16_t seg) : saved(cpu.cs) { temp_aa8e_check(seg, true); cpu.cs = seg; }
    ~CsGuard() { temp_aa8e_check(cpu.cs); cpu.cs = saved; }
    CsGuard(const CsGuard &) = delete;
    CsGuard &operator=(const CsGuard &) = delete;
};

struct IntVec {
    uint16_t off;
    uint16_t seg;
};

/* Initial vectors are unknown. Zero is no handler. */
extern IntVec int_vec[256];
void int21();
void int10();
void int33();
void int4b();
void int3();
void dispatch_int(unsigned char n);
void int31();

#define l_ax (cpu.eax.p.lo.w)
#define l_al (cpu.eax.p.lo.b.l)
#define l_ah (cpu.eax.p.lo.b.h)
#define l_eax (cpu.eax.d)
#define l_ebx (cpu.ebx.d)
#define l_bx (cpu.ebx.p.lo.w)
#define l_bl (cpu.ebx.p.lo.b.l)
#define l_bh (cpu.ebx.p.lo.b.h)
#define l_cx (cpu.cx.p.lo.w)
#define l_cl (cpu.cx.p.lo.b.l)
#define l_ch (cpu.cx.p.lo.b.h)
#define l_ecx (cpu.cx.d)
#define l_dx (cpu.edx.p.lo.w)
#define l_edx (cpu.edx.d)
#define l_dl (cpu.edx.p.lo.b.l)
#define l_dh (cpu.edx.p.lo.b.h)
#define l_si (cpu.si.p.lo.w)
#define l_di (cpu.di.p.lo.w)
#define l_bp (cpu.bp.p.lo.w)
#define l_sp (cpu.sp)
#define l_ds (cpu.ds)
#define l_es (cpu.es)
#define l_cs (cpu.cs)
#define l_ss (cpu.ss)
#define l_fs (cpu.fs)
#define l_gs (cpu.gs)
#define l_cf (cpu.cf)
#define l_zf (cpu.zf)
#define l_sf (cpu.sf)
#define l_of (cpu.of)
#define l_df (cpu.df)

/* esp: only the low word is modeled (SS:SP stays 16-bit under Triton). A read
   zero-extends it and a write truncates it. The high word is TBD and is not written.
   esi, edi and ebp are full 32-bit registers (Reg32); l_si/l_di/l_bp are their low words.
   EBP needs the full width: VRWD_RotateRoom does 66 89 C5 (mov ebp,eax) then
   66 89 E8 (mov eax,ebp) and 66 64 8B AF 0004 (mov ebp,[fs:bx+0x400]) / 66 29 E9
   (sub ecx,ebp), so a truncated EBP corrupts the camera-space depth and every wall
   is classified as culled (leaf type 0x8001). */
struct Lo16Ref {
    uint16_t &w;
    operator uint32_t() const { return w; }
    Lo16Ref &operator=(uint32_t v) {
        w = static_cast<uint16_t>(v);
        return *this;
    }
    Lo16Ref &operator=(const Lo16Ref &o) {
        w = o.w;
        return *this;
    }
};
inline Lo16Ref lo16(uint16_t &w) { return Lo16Ref{w}; }

/* Truncation helpers for the flag-setting helpers below (lo16 above is the
   ebp/esp low-word *reference*, not a truncation). */
inline uint8_t trunc8(uint32_t v) { return static_cast<uint8_t>(v); }
inline uint16_t trunc16(uint32_t v) { return static_cast<uint16_t>(v); }
#define l_esi (cpu.si.d)
#define l_edi (cpu.di.d)
#define l_ebp (cpu.bp.d)
#define l_esp (lo16(cpu.sp))

/* The EXE is a DPMI client: GetDOSMem (PMUtil 4174:00E6) gets its block from the
   VMM pool allocator at PM 5007:104C, which returns 5007:1061's
   [DS:0x2172] * block_index + [DS:0xAA74], a 16-bit SELECTOR whose linear base is
   whatever the DPMI host gave the pool block. Those blocks are the game's whole
   heap (the entry run asks for 721 KB, more than fits under 1 MB next to the
   397 KB image), so a segment value cannot be decoded as paragraphs. sel_base maps
   every allocated selector to its base in far_arena; unallocated selectors keep the
   plain seg*16 decoding the program's own units rely on. */
inline uint8_t *host_ptr32(uint16_t seg, uint32_t off) {
    if (seg == g_w32_guard_sel && off > g_w32_guard_limit)
        w32_fault(off);
    /* Only the data segment maps to g. A string copy sets ds to its source segment (nosym_4e938),
       so comparing with cpu.ds would send that source to g instead of arena. */
    if (seg == kDataSeg)
        return reinterpret_cast<uint8_t *>(&g) + off;
    /* A descriptor Triton built from GetAdr(DSEG) is an ALIAS of the program's own
       DSEG, not a far-arena block.  WALL_320's ds is exactly that:
       SetSeg(GetAdr(DSEG)+0x3AE0, limit 0x2E03) = the G area, whose bytes are the
       host DataSeg struct.  Mapped into the far arena instead, every ds global the
       16-bit side fills reads as zero and the rasterizer loads its GS/ES/FS draw
       context from ds:[0x0E]/[0x14]/[0x26] = 0 (selector 0).  This has to run
       before the window heuristic: GetNewSeg draws selectors from the same
       AA74-based pool, so the alias (0x6A50) lands inside kVmmWinFirst..kVmmWinLast
       by coincidence.  ldt_shadow_dseg_alias separates real windows, which are
       4KB-granular with far larger limits. */
    if (sel_base[seg] == kSelNone) {
        uint32_t rel = 0;
        if (ldt_shadow_dseg_alias(seg, rel)) {
            const uint32_t d = rel + off;
            if (d < sizeof(DataSeg)) {
                static uint16_t seen[8];
                bool noted = false;
                for (uint16_t &s : seen)
                    if (s == seg)
                        noted = true;
                if (!noted) {
                    seen[7] = seen[6]; seen[6] = seen[5]; seen[5] = seen[4];
                    seen[4] = seen[3]; seen[3] = seen[2]; seen[2] = seen[1];
                    seen[1] = seen[0]; seen[0] = seg;
                    std::printf("  DSEG ALIAS: sel %04X -> g+0x%X cs %04X ds %04X\n",
                                static_cast<unsigned>(seg), static_cast<unsigned>(rel),
                                static_cast<unsigned>(cpu.cs), static_cast<unsigned>(cpu.ds));
                }
                return reinterpret_cast<uint8_t *>(&g) + d;
            }
        }
    }
    /* PMVMM window segment: the chunk's base comes from the active bank's LDT shadow,
       faulting if the page is not mapped. Checked before sel_base because a window
       handle never has a sel_base entry (heap selectors start above kVmmWinLast). */
    if (seg >= kVmmWinFirst && seg <= kVmmWinLast) {
        if (uint8_t *p = vmm_window_ptr(seg, off))
            return p;
    }
    /* PMVMM per-file block selector (see vmm_block_ptr in runtime.cpp). Block
       selectors stay below 0x2000 (AddVMMFile rejects counters past it); program
       unit segments are excluded by the seg != cpu.cs test (a block selector is
       never a code segment, and lifted units read their own constants through
       l_cs). Unit 0x113C (VR_ObjDr, catalog 092C) collides numerically with block
       selector 4 + SelectorInc(8)*0x227, but it must not be excluded: the dome
       renderer (CS B210) fetches its ceiling texture page through 0x113C, and
       falling through to ldt_shadow_base would read VR_ObjDr's code bytes instead.
       vmm_block_ptr only claims a selector whose bank counter, file-info range and
       non-zero LDT-shadow entry all match (findings.md "THE DEFECT"). */
    if (seg != cpu.cs && seg >= 4 && seg < 0x2000 && (seg & 7) == 4) {
        if (uint8_t *p = vmm_block_ptr(seg, off))
            return p;
    }
    /* Heap block allocated by GetDOSMem, or a segment Triton pointed at a heap
       page through SetSeg (see ldt_shadow_base). */
    uint32_t base = sel_base[seg];
    if (base == kSelNone)
        base = ldt_shadow_base(seg);
    if (base != kSelNone) {
        const uint32_t a = base + off;
        if (a >= kFarArenaSize) {
            far_oob(seg, off, base);
            return far_arena + (kFarArenaSize - 1);
        }
        return far_arena + a;
    }
    const uint32_t a = (static_cast<uint32_t>(seg) << 4) + off;
    if (a >= kArenaSize) {
        arena_oob(seg, off);
        return arena + (kArenaSize - 1);
    }
    return arena + a;
}

inline uint8_t *host_ptr(uint16_t seg, uint16_t off) {
    return host_ptr32(seg, off);
}

/* TEMP: pointer-range watch.  ITSDEMO_PTRWATCH=<selector> ITSDEMO_PTRWOFF=<lo>-<hi>
   catches every write that lands in that block's bytes, whatever selector alias the
   writer used (the rec watch only matches the selector the writer named). */
extern uint16_t g_ptr_watch_sel;
extern uint32_t g_ptr_watch_lo, g_ptr_watch_hi;
extern int g_ptr_watch_budget;
extern int g_ptr_watch_skip;
extern int g_ptr_watch_nz;
inline void ptr_watch_note(uint8_t *p, unsigned n, unsigned long long v,
                           uint16_t seg, uint32_t off32) {
    if (!g_ptr_watch_sel || g_ptr_watch_budget <= 0)
        return;
    /* TEMP fix: resolve the watched block through the full host_ptr32 path so a
       PMVMM window selector (vmm_window_ptr mapping, not far_arena) also matches. */
    uint8_t *lo = host_ptr32(g_ptr_watch_sel, g_ptr_watch_lo);
    uint8_t *hi = host_ptr32(g_ptr_watch_sel, g_ptr_watch_hi);
    if (p < lo || p > hi)
        return;
    /* TEMP: ITSDEMO_PTRWNONZERO=1 ignores zero-value writes (the queue zeroing). */
    if (g_ptr_watch_nz && v == 0)
        return;
    /* TEMP: ITSDEMO_PTRWSKIP ignores the leading hits (the table's own fills). */
    if (g_ptr_watch_skip > 0) {
        --g_ptr_watch_skip;
        return;
    }
    if (--g_ptr_watch_budget <= 0)
        return;
    temp_printf("  PTRWR %04X:%05X n=%u v=%08llX  via %04X:%05X cs=%04X ds=%04X\n",
                static_cast<unsigned>(g_ptr_watch_sel), static_cast<unsigned>(p - lo),
                n, v, static_cast<unsigned>(seg), off32,
                static_cast<unsigned>(cpu.cs), static_cast<unsigned>(cpu.ds));
    temp_backtrace(1, 12);
}

struct Mem8 {
    uint8_t *p;
    uint16_t seg;      /* TEMP: the segment this access was made through */
    uint32_t off32;    /* TEMP: and its offset */
    operator uint8_t() const { return *p; }
    Mem8 &operator=(uint8_t v) {
        if (onlyvr_veto(p))
            return *this;
        *p = v;
        if (!g_no_watch) {
        vram_check(p, 1, v); /* TEMP */
        far_check(p, 1, seg, off32, v); /* TEMP */
        if (temp_watch_overlap(p, 1)) temp_watch_hit(p, 1, v, seg, off32); /* TEMP */
        ptr_watch_note(p, 1, v, seg, off32); /* TEMP */
        rec_watch_note(seg, off32, v, 1); /* TEMP */
        }
        seg_record_note(seg, off32);
        return *this;
    }
};

struct Mem16 {
    uint8_t *p;
    uint16_t seg;      /* TEMP: the segment this access was made through */
    uint32_t off32;    /* TEMP: and its offset */
    operator uint16_t() const {
        return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
    }
    Mem16 &operator=(uint16_t v) {
        p[0] = static_cast<uint8_t>(v);
        p[1] = static_cast<uint8_t>(v >> 8);
        if (!g_no_watch) {
        vram_check(p, 2, v); /* TEMP */
        far_check(p, 2, seg, off32, v); /* TEMP */
        if (temp_watch_overlap(p, 2)) temp_watch_hit(p, 2, v, seg, off32); /* TEMP */
        ptr_watch_note(p, 2, v, seg, off32); /* TEMP */
        rec_watch_note(seg, off32, v, 2); /* TEMP */
        }
        seg_record_note(seg, off32);
        return *this;
    }
};

inline Mem8 mem8(uint16_t seg, uint16_t off) { return Mem8{host_ptr(seg, off), seg, off}; }
inline Mem16 mem16(uint16_t seg, uint16_t off) { return Mem16{host_ptr(seg, off), seg, off}; }
struct Mem32 {
    uint8_t *p;
    uint16_t seg;      /* TEMP: the segment this access was made through */
    uint32_t off32;    /* TEMP: and its offset */
    operator uint32_t() const {
        return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
               (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
    }
    Mem32 &operator=(uint32_t v) {
        p[0] = static_cast<uint8_t>(v);
        p[1] = static_cast<uint8_t>(v >> 8);
        p[2] = static_cast<uint8_t>(v >> 16);
        p[3] = static_cast<uint8_t>(v >> 24);
        if (!g_no_watch) {
        vram_check(p, 4, v); /* TEMP */
        far_check(p, 4, seg, off32, v); /* TEMP */
        if (temp_watch_overlap(p, 4)) temp_watch_hit(p, 4, v, seg, off32); /* TEMP */
        ptr_watch_note(p, 4, v, seg, off32); /* TEMP */
        rec_watch_note(seg, off32, v, 4); /* TEMP */
        }
        seg_record_note(seg, off32);
        return *this;
    }
};
inline Mem32 mem32(uint16_t seg, uint16_t off) { return Mem32{host_ptr(seg, off), seg, off}; }

/* ---- 32-bit flat model for the .32 engine modules (develop/analysis/lift32.py) ----
   A .32 module is one flat 32-bit code+data image loaded in a single DOS block whose
   selector is both CS and DS (the entries do `mov ds, word ptr cs:[0xc4]`, and the
   loader installs the block's own selector there). Its data references are full
   32-bit displacements from the block base - VRVECLIN.32 reaches 0x11b24 - so the
   mem8/mem16/mem32 helpers, which take a 16-bit offset, would truncate them. */
inline Mem8 fm8(uint16_t seg, uint32_t off) { return Mem8{host_ptr32(seg, off), seg, off}; }
inline Mem16 fm16(uint16_t seg, uint32_t off) { return Mem16{host_ptr32(seg, off), seg, off}; }
inline Mem32 fm32(uint16_t seg, uint32_t off) { return Mem32{host_ptr32(seg, off), seg, off}; }

/* ---- ISA port model -----------------------------------------------------
   Lifted VGA / timer / PIC code programs hardware ports directly. The host
   renders from VRAM, so writes are remembered in a flat map and reads echo
   them back. Two ports need more than echo: 0x3DA (VGA Input Status #1) and
   0x3C0/0x3C1 (attribute controller status) are polled by retrace and
   flip-flop wait loops, so a free-running counter supplies their status bits
   and keeps those loops terminating. */
extern uint8_t g_port_map[0x10000];
extern uint32_t g_port_tick;

/* Sound Blaster DSP emulation (ports 0x226/0x22A/0x22C/0x22E, implemented in
   runtime.cpp): the SB_Driver probe resets the DSP and reads version 0x0201
   back through the data ports. Returns false when the port is not emulated. */
bool sb_dsp_in(uint16_t port, uint8_t *out);
bool sb_dsp_out(uint16_t port, uint8_t v);

/* 8237 DMA model for the SB 8-bit channel (runtime.cpp): the SB_Driver
   programs ch1 base/page and count 0x1FFF (8K PCM block) and the DSP time
   constant sets the consumption rate; the DMA-count read must decrease with
   the virtual clock or the PMSound pump never runs (findings.md). */
bool isa_dma_in(uint16_t port, uint8_t *out);
bool isa_dma_out(uint16_t port, uint8_t v);
double isa_dma_consumed(void);   /* total DMA samples consumed since start */
bool isa_dma_running(void);      /* ch1 is armed (the transfer clock runs) */
double isa_dma_rate(void);       /* sample rate from the DSP time constant */
extern double g_host_vclk;       /* seconds; advanced by HostServiceTimers */

/* WASAPI device playback position in samples since the render stream started
   (host_impl.cpp). Returns -1.0 when no output device is active; the 8237
   model then falls back to the g_host_vclk integration (main 3bbf7c7). */
double HostDevicePosition(void);

/* PCM output state written by lifted code, read by host_impl HostAudioPump:
   mixer write position (nosym_412a6) and master volume byte (SetMasterVol). */
extern uint16_t g_mixer_write_pos;
extern double g_mixer_total;   /* total samples the mixer has written */
extern uint16_t g_mixer_anchor; /* TEMP (audio crackle): DMA position returned to the mixer */
extern uint16_t g_mixer_bp2;    /* TEMP (audio crackle): samples the mixer asked to fill */
unsigned isa_dma_block(void);  /* TEMP (audio crackle): the 8237 transfer block */
extern unsigned long long g_dma_arms;  /* TEMP (audio crackle): DMA (re)starts */
unsigned isa_dma_count(void);          /* TEMP (audio crackle): 8237 reload count */
extern uint16_t g_dmapos_self;         /* TEMP (audio crackle): DMAPos probe */
extern uint16_t g_dmapos_port;
extern uint16_t g_dmapos_first;
extern uint16_t g_dmapos_ret;


inline uint8_t port_in8(uint16_t port) {
    if (port == 0x3da) {                      /* bit 7 = vertical retrace */
        g_port_tick += 0x20;
        return static_cast<uint8_t>(g_port_tick & 0x80);
    }
    if (port == 0x3c0 || port == 0x3c1) {     /* attribute status read */
        g_port_tick += 0x20;
        return static_cast<uint8_t>(g_port_tick & 0x20);
    }
    { uint8_t v; if (sb_dsp_in(port, &v)) return v; }
    { uint8_t v; if (isa_dma_in(port, &v)) return v; }
    return g_port_map[port];
}

inline uint16_t port_in16(uint16_t port) {
    return static_cast<uint16_t>(port_in8(port) |
                                 (port_in8(static_cast<uint16_t>(port + 1)) << 8));
}

inline void port_out8(uint16_t port, uint8_t value) {
    if (sb_dsp_out(port, value)) return;
    if (isa_dma_out(port, value)) return;
    g_port_map[port] = value;
}

inline void port_out16(uint16_t port, uint16_t value) {
    port_out8(port, static_cast<uint8_t>(value));
    port_out8(static_cast<uint16_t>(port + 1), static_cast<uint8_t>(value >> 8));
}

/* unknown: LAR access rights are not proven for this host. AX is left unchanged. */
inline void lar16(uint16_t &ax, uint16_t selector) {
    (void)ax;
    (void)selector;
}

void call_far_mem(uint16_t seg, uint16_t off);

/* Lifted functions reachable only through indirect far calls (call far [mem]).
   lookup_far_target (far_targets.cpp) maps a runtime CS:IP to its lift;
   call_far_mem pushes the fake return frame and invokes it, so the target's
   ret_far(k) pops the frame and its k bytes of args exactly as on the EXE. */
typedef void (*FarFn)(void);
FarFn lookup_far_target(uint16_t cs, uint16_t ip);

/* Non-Host allocator behind GetDOSMem: returns the segment of a new block of bytes (16-byte aligned), or 0 when the arena is full. */
uint16_t DosMemAllocSeg(uint32_t bytes);
uint16_t DosMemResizeSeg(uint16_t sel, uint32_t bytes);

/* Reserve a free block covering [start, start+bytes) in the arena so a later
   GetDOSMem of that size lands at that exact linear address (used for the PMVMM
   heap block, which must sit at the linear base InitDOSHeapManager computes). */
void DosMemReserveAt(uint32_t start, uint32_t bytes);

/* The matching free behind FreeDOSMem: releases the block whose segment is seg. */
void DosMemFreeSeg(uint16_t seg);

/* Return pops, emitted before `return` after leave(): the return address (2 bytes near, 4 far)
   and n bytes of arguments. The caller pushes the return address (emit_call in decompile_range.py). */
inline void ret_near(uint16_t n) { cpu.sp = static_cast<uint16_t>(cpu.sp + 2 + n); }
inline void ret_far(uint16_t n) { cpu.sp = static_cast<uint16_t>(cpu.sp + 4 + n); }
/* 32-bit code segment (the .32 modules): an unprefixed call/ret moves a 4-byte EIP, and an
   unprefixed retf pops EIP(4)+CS(4). The modules keep a 16-bit stack operand size, so the
   frame itself (push bp / enter / leave) is 2 bytes wide while the return addresses are 4:
   a near-called function's first argument sits at [bp+6] and a far-called entry's at [bp+0xA].
   The 66-prefixed variants below are the narrow (16-bit) frames, which the modules never use. */
inline void ret_near32(uint16_t n) { cpu.sp = static_cast<uint16_t>(cpu.sp + 4 + n); }
inline void ret_far32(uint16_t n) { cpu.sp = static_cast<uint16_t>(cpu.sp + 8 + n); }
inline void ret_near16(uint16_t n) { cpu.sp = static_cast<uint16_t>(cpu.sp + 2 + n); }
inline void ret_far16(uint16_t n) { cpu.sp = static_cast<uint16_t>(cpu.sp + 4 + n); }
/* The .32 modules end their unreachable-code paths with a register-poison block plus int3.
   Reaching one means the emulation fed a routine bad state, so report it and stop the frame
   instead of running on (a fall-through here would re-enter the owning function's body). */
inline void int3_trap(uint32_t addr) {
    std::fprintf(stderr, "INT3 trap at %04X:%05X (sp=%04X bp=%04X ds=%04X es=%04X)\n",
                 static_cast<unsigned>(cpu.cs), static_cast<unsigned>(addr),
                 static_cast<unsigned>(cpu.sp), static_cast<unsigned>(cpu.bp.p.lo.w),
                 static_cast<unsigned>(cpu.ds), static_cast<unsigned>(cpu.es));
    std::fflush(stderr);
}
/* 66 ff /3 call dword far m16:32: reads the 32-bit offset at seg:off and the selector at seg:off+4.
   When the slot points inside a loaded .32 module whose entry has been lifted, this pushes the
   8-byte frame (4-byte offset, 4-byte selector) and runs the lifted function with CS=DS=module. */
void call_far32_mem(uint16_t seg, uint16_t off);
void call_far32_mem_n(uint16_t seg, uint16_t off, uint16_t args);

/* .32 engine modules loaded by Load32BitCode (data/megafile/*.32). The block selector is
   both the module's CS and its DS, and the loader installs it at image+0xC4, which is what
   every entry's `mov ds, word ptr cs:[0xc4]` reads. */
struct Module32 {
    uint16_t sel;
    uint32_t size;
    char name[16];
};
/* Triton re-loads the engine modules per scene (VRVECLIN three times by run 358), and each
   load gets its own selector, so the table keeps every load rather than replacing it. */
constexpr int kMaxModules32 = 32;
extern Module32 g_modules32[kMaxModules32];
extern int g_nmodules32;
void register_module32(uint16_t sel, uint32_t size, const char *name);
const Module32 *module32_of(uint16_t sel);

/* Lifted .32 entry points, defined by lifted/far32_targets.cpp. The selectors are assigned at
   load time, so the table keys on (module name, image offset) instead of (sel, offset);
   lookup_fn32 resolves the selector to its module through g_modules32 first. */
FarFn lookup_fn32_named(const char *module, uint32_t off);
FarFn lookup_fn32(uint16_t sel, uint32_t off);
/* ff /4 jmp far m16:16 and 66 ff /4 jmp far m16:32: tail jumps. The target
   is read but the callee does not run yet; the body returns right after. */
void jmp_far_mem(uint16_t seg, uint16_t off);
void jmp_far32_mem(uint16_t seg, uint16_t off);
/* Call a far routine inside the TP caller's `ZeroDivideException = 0 .. 1` window.
   A host divide-by-zero in a .32 module there is the Triton #DE: the draw op is
   abandoned, every register is restored and the callee's far return (4-byte frame +
   `arg_bytes`) is popped. */
void call_far_de_guarded(FarFn fn, uint16_t arg_bytes);
/* ff /2 call and ff /4 jmp, near, through a 32-bit slot inside a .32 module. The module
   patches the displacement field of these instructions at load time, so both the slot
   address and the target are resolved at run time against the lifted-entry table. */
void call_ind32(uint16_t seg, uint32_t addr);
void jmp_ind32(uint16_t seg, uint32_t addr);
/* ff d0 call ax: the target is the AX value. The callee does not run yet. */
void call_near_ax(uint16_t target);
void jmp16_reg(uint16_t target);

/* TEMP: printf-safe memory reads. mem16/mem32 return proxy objects, so passing
   them straight to a variadic printf passes the host pointer instead. */
inline unsigned w16(uint16_t seg, uint16_t off) {
    return static_cast<unsigned>(static_cast<uint16_t>(mem16(seg, off)));
}
inline unsigned w32(uint16_t seg, uint16_t off) {
    return static_cast<unsigned>(static_cast<uint32_t>(mem32(seg, off)));
}

inline uint16_t ds16(uint16_t off) {
    uint8_t *p = reinterpret_cast<uint8_t *>(&g) + off;
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
}

inline void push(uint16_t v) {
    cpu.sp = static_cast<uint16_t>(cpu.sp - 2);
    mem16(cpu.ss, cpu.sp) = v;
}

/* 66 52 push edx: writes both words of edx. */
inline void push32(uint32_t v) {
    cpu.sp = static_cast<uint16_t>(cpu.sp - 4);
    mem16(cpu.ss, cpu.sp) = static_cast<uint16_t>(v);
    mem16(cpu.ss, static_cast<uint16_t>(cpu.sp + 2)) = static_cast<uint16_t>(v >> 16);
}

/* 66 57 push edi: writes both words of edi. */
inline void push32_di() {
    cpu.sp = static_cast<uint16_t>(cpu.sp - 4);
    mem16(cpu.ss, cpu.sp) = cpu.di.p.lo.w;
    mem16(cpu.ss, static_cast<uint16_t>(cpu.sp + 2)) = cpu.di.p.hi;
}

/* 66 5a pop edx: reads both words of edx. */
inline uint32_t pop32() {
    uint32_t v = static_cast<uint32_t>(mem16(cpu.ss, cpu.sp)) |
                 (static_cast<uint32_t>(mem16(cpu.ss, static_cast<uint16_t>(cpu.sp + 2))) << 16);
    cpu.sp = static_cast<uint16_t>(cpu.sp + 4);
    return v;
}

/* 66 5f pop edi: reads both words of edi. Mirror of push32_di. */
inline void pop32_di() {
    cpu.di.d = static_cast<uint32_t>(mem16(cpu.ss, cpu.sp)) |
               (static_cast<uint32_t>(mem16(cpu.ss, static_cast<uint16_t>(cpu.sp + 2))) << 16);
    cpu.sp = static_cast<uint16_t>(cpu.sp + 4);
}

/* Low-word push for ESP/EBP/ESI/EDI in pushad. Mirror of push32_di. */
inline void push32_lo(uint16_t v) {
    cpu.sp = static_cast<uint16_t>(cpu.sp - 4);
    mem16(cpu.ss, cpu.sp) = v;
}

/* 66 60 pushad: pushes EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI in that order. ESP/EBP write only the low word; their high words are not modeled and are not written. */
inline void pushad32() {
    uint16_t esp0 = cpu.sp;
    push32(l_eax);
    push32(l_ecx);
    push32(l_edx);
    push32(l_ebx);
    push32_lo(esp0);
    push32(l_ebp);
    push32(l_esi);
    push32(l_edi);
}

/* Reads a 32-bit value at SS:off. Used by popad. */
inline uint32_t read32_ss(uint16_t off) {
    return static_cast<uint32_t>(mem16(cpu.ss, off)) |
           (static_cast<uint32_t>(mem16(cpu.ss, static_cast<uint16_t>(off + 2))) << 16);
}

/* 66 61 popad: pops EDI, ESI, EBP, (ESP discarded), EBX, EDX, ECX, EAX. EBP writes only the low word; its high word is not modeled. */
inline void popad32() {
    uint16_t s = cpu.sp;
    cpu.di.d = read32_ss(s);
    cpu.si.d = read32_ss(static_cast<uint16_t>(s + 4));
    cpu.bp.d = read32_ss(static_cast<uint16_t>(s + 8));
    l_ebx = read32_ss(static_cast<uint16_t>(s + 16));
    l_edx = read32_ss(static_cast<uint16_t>(s + 20));
    l_ecx = read32_ss(static_cast<uint16_t>(s + 24));
    l_eax = read32_ss(static_cast<uint16_t>(s + 28));
    cpu.sp = static_cast<uint16_t>(s + 32);
}

/* 60 pusha (16-bit): pushes AX, CX, DX, BX, original SP, BP, SI, DI in that order. */
inline void pusha16() {
    uint16_t sp0 = cpu.sp;
    push(l_ax);
    push(l_cx);
    push(l_dx);
    push(l_bx);
    push(sp0);
    push(l_bp);
    push(l_si);
    push(l_di);
}

/* 66 26 2b 7f 2c sub edi,[es:bx+0x2c] */
inline void sub32_di_mem(uint16_t seg, uint16_t off) {
    uint32_t a = cpu.di.d;
    uint32_t b = mem32(seg, off);
    uint32_t r = static_cast<uint32_t>(a - b);
    cpu.cf = a < b;
    cpu.of = ((a ^ b) & (a ^ r) & 0x80000000u) != 0;
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80000000u) != 0;
    cpu.di.d = r;
}

inline uint16_t pop() {
    uint16_t v = mem16(cpu.ss, cpu.sp);
    cpu.sp = static_cast<uint16_t>(cpu.sp + 2);
    return v;
}

/* 61 popa (16-bit): pops DI, SI, BP, (SP discarded), BX, DX, CX, AX. Reverse of pusha16. */
inline void popa16() {
    cpu.di.p.lo.w = pop();
    cpu.si.p.lo.w = pop();
    cpu.bp.p.lo.w = pop();
    (void)pop();
    l_bx = pop();
    l_dx = pop();
    l_cx = pop();
    l_ax = pop();
}

inline uint16_t flags_word() {
    return static_cast<uint16_t>(
        0x0002 |
        (cpu.cf ? 0x0001 : 0) |
        (cpu.zf ? 0x0040 : 0) |
        (cpu.sf ? 0x0080 : 0) |
        (cpu.df < 0 ? 0x0400 : 0) |
        (cpu.of ? 0x0800 : 0) |
        (cpu.fl_upper & 0xF000));
}

inline void popf() {
    uint16_t v = pop();
    cpu.cf = (v & 0x0001) != 0;
    cpu.zf = (v & 0x0040) != 0;
    cpu.sf = (v & 0x0080) != 0;
    cpu.df = (v & 0x0400) ? -1 : 1;
    cpu.of = (v & 0x0800) != 0;
    cpu.fl_upper = static_cast<uint16_t>(v & 0xF000);
}

inline uint32_t flags_dword() {
    return static_cast<uint32_t>(flags_word()) | (cpu.ac ? 0x40000u : 0);
}

inline void popfd() {
    uint32_t v = pop32();
    cpu.cf = (v & 0x0001) != 0;
    cpu.zf = (v & 0x0040) != 0;
    cpu.sf = (v & 0x0080) != 0;
    cpu.df = (v & 0x0400) ? -1 : 1;
    cpu.of = (v & 0x0800) != 0;
    cpu.fl_upper = static_cast<uint16_t>(v & 0xF000);
    cpu.ac = (v & 0x40000u) != 0;
}

/* 4D96F runs before GoProtected. 4D69C returns 0 when PE is clear, so OSMode stays 0. */
inline uint16_t smsw() {
    return 0x0000;
}

inline void enter(uint16_t n) {
    push(cpu.bp.p.lo.w);
    cpu.bp.p.lo.w = cpu.sp;
    cpu.sp = static_cast<uint16_t>(cpu.sp - n);
}

inline void leave() {
    cpu.sp = cpu.bp.p.lo.w;
    cpu.bp.p.lo.w = pop();
}

/* 66 c8 enter imm16,0 in a 32-bit code segment: the 66 prefix keeps the stack operand size
   16-bit, so only BP's low word is pushed (2 bytes) and BP=SP afterwards. The .32 modules are
   entered from 16-bit code, so SS:SP stays 16-bit and EBP's high word is left as the caller
   left it (an unprefixed enter would push 4 bytes instead). */
inline void enter16(uint16_t n) {
    push(cpu.bp.p.lo.w);
    cpu.bp.p.lo.w = cpu.sp;
    cpu.sp = static_cast<uint16_t>(cpu.sp - n);
}

inline void leave16() {
    cpu.sp = cpu.bp.p.lo.w;
    cpu.bp.p.lo.w = pop();
}

inline void enter32(uint16_t n) {
    push32(cpu.bp.d);
    cpu.bp.d = cpu.sp;
    cpu.sp = static_cast<uint16_t>(cpu.sp - n);
}

inline void leave32() {
    cpu.sp = cpu.bp.p.lo.w;
    cpu.bp.d = pop32();
}

inline void flags_log8(uint8_t r) {
    cpu.cf = 0;
    cpu.of = 0;
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80) != 0;
}

inline void flags_log16(uint16_t r) {
    cpu.cf = 0;
    cpu.of = 0;
    cpu.zf = r == 0;
    cpu.sf = (r & 0x8000) != 0;
}

inline void flags_log32(uint32_t r) {
    cpu.cf = 0;
    cpu.of = 0;
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80000000u) != 0;
}

inline void flags_sub8(uint8_t a, uint8_t b) {
    uint8_t r = static_cast<uint8_t>(a - b);
    cpu.cf = a < b;
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80) != 0;
    cpu.of = ((a ^ b) & (a ^ r) & 0x80) != 0;
}

inline void flags_sub16(uint16_t a, uint16_t b) {
    uint16_t r = static_cast<uint16_t>(a - b);
    cpu.cf = a < b;
    cpu.zf = r == 0;
    cpu.sf = (r & 0x8000) != 0;
    cpu.of = ((a ^ b) & (a ^ r) & 0x8000) != 0;
}

inline void flags_sub32(uint32_t a, uint32_t b) {
    uint32_t r = a - b;
    cpu.cf = a < b;
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80000000u) != 0;
    cpu.of = ((a ^ b) & (a ^ r) & 0x80000000u) != 0;
}

inline uint32_t add32(uint32_t a, uint32_t b) {
    uint64_t r = static_cast<uint64_t>(a) + b;
    uint32_t lo = static_cast<uint32_t>(r);
    cpu.cf = r > 0xFFFFFFFFull;
    cpu.zf = lo == 0;
    cpu.sf = (lo & 0x80000000u) != 0;
    cpu.of = ((~(a ^ b) & (a ^ lo) & 0x80000000u) != 0);
    return lo;
}

inline uint32_t adc32(uint32_t a, uint32_t b) {
    uint64_t r = static_cast<uint64_t>(a) + b + cpu.cf;
    uint32_t lo = static_cast<uint32_t>(r);
    cpu.cf = r > 0xFFFFFFFFull;
    cpu.zf = lo == 0;
    cpu.sf = (lo & 0x80000000u) != 0;
    cpu.of = ((~(a ^ b) & (a ^ lo) & 0x80000000u) != 0);
    return lo;
}

inline uint32_t sub32(uint32_t a, uint32_t b) {
    flags_sub32(a, b);
    return static_cast<uint32_t>(a - b);
}

inline uint32_t sbb32(uint32_t a, uint32_t b) {
    uint64_t need = static_cast<uint64_t>(b) + cpu.cf;
    uint32_t lo = static_cast<uint32_t>(a - need);
    cpu.cf = static_cast<uint64_t>(a) < need;
    cpu.zf = lo == 0;
    cpu.sf = (lo & 0x80000000u) != 0;
    cpu.of = ((a ^ b) & (a ^ lo) & 0x80000000u) != 0;
    return lo;
}

inline uint8_t add8(uint8_t a, uint8_t b) {
    uint16_t r = static_cast<uint16_t>(a) + b;
    cpu.cf = r > 0xFF;
    uint8_t lo = static_cast<uint8_t>(r);
    cpu.zf = lo == 0;
    cpu.sf = (lo & 0x80) != 0;
    cpu.of = ((~(a ^ b) & (a ^ lo) & 0x80) != 0);
    return lo;
}

inline uint16_t add16(uint16_t a, uint16_t b) {
    uint32_t r = static_cast<uint32_t>(a) + b;
    cpu.cf = r > 0xFFFF;
    uint16_t lo = static_cast<uint16_t>(r);
    cpu.zf = lo == 0;
    cpu.sf = (lo & 0x8000) != 0;
    cpu.of = ((~(a ^ b) & (a ^ lo) & 0x8000) != 0);
    return lo;
}

inline uint8_t adc8(uint8_t a, uint8_t b) {
    uint16_t r = static_cast<uint16_t>(a) + b + cpu.cf;
    cpu.cf = r > 0xFF;
    uint8_t lo = static_cast<uint8_t>(r);
    cpu.zf = lo == 0;
    cpu.sf = (lo & 0x80) != 0;
    cpu.of = ((~(a ^ b) & (a ^ lo) & 0x80) != 0);
    return lo;
}

inline uint16_t adc16(uint16_t a, uint16_t b) {
    uint32_t r = static_cast<uint32_t>(a) + b + cpu.cf;
    cpu.cf = r > 0xFFFF;
    uint16_t lo = static_cast<uint16_t>(r);
    cpu.zf = lo == 0;
    cpu.sf = (lo & 0x8000) != 0;
    cpu.of = ((~(a ^ b) & (a ^ lo) & 0x8000) != 0);
    return lo;
}

inline uint8_t sub8(uint8_t a, uint8_t b) {
    flags_sub8(a, b);
    return static_cast<uint8_t>(a - b);
}

inline uint16_t sub16(uint16_t a, uint16_t b) {
    flags_sub16(a, b);
    return static_cast<uint16_t>(a - b);
}

inline uint16_t sbb16(uint16_t a, uint16_t b) {
    uint32_t need = static_cast<uint32_t>(b) + cpu.cf;
    uint32_t r = static_cast<uint32_t>(a) - need;
    cpu.cf = static_cast<uint32_t>(a) < need;
    uint16_t lo = static_cast<uint16_t>(r);
    cpu.zf = lo == 0;
    cpu.sf = (lo & 0x8000) != 0;
    cpu.of = ((a ^ b) & (a ^ lo) & 0x8000) != 0;
    return lo;
}

inline uint8_t sbb8(uint8_t a, uint8_t b) {
    uint16_t need = static_cast<uint16_t>(b) + cpu.cf;
    uint16_t r = static_cast<uint16_t>(a) - need;
    cpu.cf = a < need;
    uint8_t lo = static_cast<uint8_t>(r);
    cpu.zf = lo == 0;
    cpu.sf = (lo & 0x80) != 0;
    cpu.of = ((a ^ b) & (a ^ lo) & 0x80) != 0;
    return lo;
}

inline uint16_t neg16(uint16_t a) {
    uint16_t r = static_cast<uint16_t>(0 - a);
    cpu.cf = a != 0;
    cpu.zf = r == 0;
    cpu.sf = (r & 0x8000) != 0;
    cpu.of = a == 0x8000;
    return r;
}

inline uint8_t neg8(uint8_t a) {
    uint8_t r = static_cast<uint8_t>(0 - a);
    cpu.cf = a != 0;
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80) != 0;
    cpu.of = a == 0x80;
    return r;
}

inline uint16_t inc16(uint16_t a) {
    uint16_t r = static_cast<uint16_t>(a + 1);
    cpu.zf = r == 0;
    cpu.sf = (r & 0x8000) != 0;
    cpu.of = a == 0x7FFF;
    return r;
}

inline uint8_t inc8(uint8_t a) {
    uint8_t r = static_cast<uint8_t>(a + 1);
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80) != 0;
    cpu.of = a == 0x7F;
    return r;
}

inline uint16_t dec16(uint16_t a) {
    uint16_t r = static_cast<uint16_t>(a - 1);
    cpu.zf = r == 0;
    cpu.sf = (r & 0x8000) != 0;
    cpu.of = a == 0x8000;
    return r;
}

inline uint8_t dec8(uint8_t a) {
    uint8_t r = static_cast<uint8_t>(a - 1);
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80) != 0;
    cpu.of = a == 0x80;
    return r;
}

inline uint16_t imul16(uint16_t a, uint16_t b) {
    int32_t r = static_cast<int32_t>(static_cast<int16_t>(a)) *
                static_cast<int32_t>(static_cast<int16_t>(b));
    uint16_t lo = static_cast<uint16_t>(r);
    cpu.cf = cpu.of = (r != static_cast<int32_t>(static_cast<int16_t>(lo)));
    cpu.zf = lo == 0;
    cpu.sf = (lo & 0x8000) != 0;
    return lo;
}

/* 66 69 / 66 6b imul r32, r/m32, imm: low 32 bits, signed. CF/OF when the product does not fit. */
inline uint32_t imul32(uint32_t a, uint32_t b) {
    int64_t r = static_cast<int64_t>(static_cast<int32_t>(a)) *
                static_cast<int64_t>(static_cast<int32_t>(b));
    uint32_t lo = static_cast<uint32_t>(r);
    cpu.cf = cpu.of = (r != static_cast<int64_t>(static_cast<int32_t>(lo)));
    cpu.zf = lo == 0;
    cpu.sf = (lo & 0x80000000u) != 0;
    return lo;
}

inline void mul16_dxax(uint16_t &dx, uint16_t &ax, uint16_t factor) {
    uint32_t result = static_cast<uint32_t>(ax) * factor;
    ax = static_cast<uint16_t>(result);
    dx = static_cast<uint16_t>(result >> 16);
    cpu.cf = cpu.of = dx != 0;
}

inline void imul16_dxax(uint16_t &dx, uint16_t &ax, uint16_t factor) {
    int32_t result = static_cast<int32_t>(static_cast<int16_t>(ax)) *
                     static_cast<int32_t>(static_cast<int16_t>(factor));
    ax = static_cast<uint16_t>(result);
    dx = static_cast<uint16_t>(static_cast<uint32_t>(result) >> 16);
    cpu.cf = cpu.of = (result != static_cast<int32_t>(static_cast<int16_t>(ax)));
}

// shld r/m16, r16, cl: dest<<count, low bits filled from src (matches the
// 8086 fallback loop's DX:AX double-shift for count >= 16).
inline uint16_t shld16(uint16_t dest, uint16_t src, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return dest;
    cpu.cf = ((dest >> (16 - count)) & 1) != 0;
    uint16_t r;
    if (count < 16)
        r = static_cast<uint16_t>((static_cast<uint32_t>(dest) << count) | (src >> (16 - count)));
    else
        r = static_cast<uint16_t>(src << (count - 16));
    cpu.zf = r == 0;
    cpu.sf = (r & 0x8000) != 0;
    cpu.of = 0;
    return r;
}

inline uint16_t rcl16(uint16_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    while (count-- != 0) {
        uint8_t old_cf = cpu.cf;
        cpu.cf = (value & 0x8000) != 0;
        value = static_cast<uint16_t>((value << 1) | old_cf);
    }
    return value;
}

inline uint16_t rcr16(uint16_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    while (count-- != 0) {
        uint8_t old_cf = cpu.cf;
        cpu.cf = (value & 0x1) != 0;
        value = static_cast<uint16_t>((value >> 1) | (old_cf << 15));
    }
    return value;
}

inline uint8_t rcr8(uint8_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    while (count-- != 0) {
        uint8_t old_cf = cpu.cf;
        cpu.cf = (value & 0x1) != 0;
        value = static_cast<uint8_t>((value >> 1) | (old_cf << 7));
    }
    return value;
}

inline uint8_t rcl8(uint8_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    while (count-- != 0) {
        uint8_t old_cf = cpu.cf;
        cpu.cf = (value & 0x80) != 0;
        value = static_cast<uint8_t>((value << 1) | old_cf);
    }
    return value;
}

inline uint32_t rcl32(uint32_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    while (count-- != 0) {
        uint8_t old_cf = cpu.cf;
        cpu.cf = (value & 0x80000000u) != 0;
        value = (value << 1) | old_cf;
    }
    return value;
}

inline uint32_t rcr32(uint32_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    while (count-- != 0) {
        uint8_t old_cf = cpu.cf;
        cpu.cf = (value & 1) != 0;
        value = (value >> 1) | (old_cf << 31);
    }
    return value;
}

inline uint8_t ror8(uint8_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    value = static_cast<uint8_t>((value >> count) | (value << (8 - count)));
    cpu.cf = (value & 0x80) != 0;
    return value;
}

inline uint16_t ror16(uint16_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    value = static_cast<uint16_t>((value >> count) | (value << (16 - count)));
    cpu.cf = (value & 0x8000) != 0;
    return value;
}

inline uint32_t ror32(uint32_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    value = (value >> count) | (value << (32 - count));
    cpu.cf = (value & 0x80000000u) != 0;
    return value;
}

inline uint32_t rol32(uint32_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    value = (value << count) | (value >> (32 - count));
    cpu.cf = (value & 1) != 0;
    return value;
}

inline uint16_t rol16(uint16_t value, unsigned count) {
    count &= 0x0F;
    if (count == 0)
        return value;
    value = static_cast<uint16_t>((value << count) | (value >> (16 - count)));
    cpu.cf = (value & 1) != 0;
    return value;
}

inline uint32_t sar32(uint32_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    cpu.cf = ((value >> (count - 1)) & 1) != 0;
    value = static_cast<uint32_t>(static_cast<int32_t>(value) >> count);
    cpu.zf = value == 0;
    cpu.sf = (value & 0x80000000u) != 0;
    cpu.of = 0;
    return value;
}

inline uint16_t sar16(uint16_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    cpu.cf = ((value >> (count > 16 ? 15 : count - 1)) & 1) != 0;
    value = static_cast<uint16_t>(static_cast<int16_t>(value) >> (count > 15 ? 15 : count));
    cpu.zf = value == 0;
    cpu.sf = (value & 0x8000u) != 0;
    cpu.of = 0;
    return value;
}

inline uint32_t shl32(uint32_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    cpu.cf = ((value >> (32 - count)) & 1) != 0;
    value <<= count;
    cpu.zf = value == 0;
    cpu.sf = (value & 0x80000000u) != 0;
    cpu.of = ((value >> 31) ^ cpu.cf) != 0;
    return value;
}

inline uint32_t shr32(uint32_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    cpu.cf = ((value >> (count - 1)) & 1) != 0;
    value >>= count;
    cpu.zf = value == 0;
    cpu.sf = (value & 0x80000000u) != 0;
    cpu.of = (value & 0x80000000u) != 0;
    return value;
}

inline uint16_t shl16(uint16_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    if (count > 16) {
        cpu.cf = 0;
        value = 0;
    } else {
        cpu.cf = ((value >> (16 - count)) & 1) != 0;
        value = static_cast<uint16_t>(value << count);
    }
    cpu.zf = value == 0;
    cpu.sf = (value & 0x8000u) != 0;
    cpu.of = ((value >> 15) ^ cpu.cf) != 0;
    return value;
}

inline uint16_t shr16(uint16_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    if (count >= 16) {
        cpu.cf = (count == 16) ? ((value >> 15) & 1) : 0;
        value = 0;
    } else {
        cpu.cf = ((value >> (count - 1)) & 1) != 0;
        value >>= count;
    }
    cpu.zf = value == 0;
    cpu.sf = (value & 0x8000u) != 0;
    cpu.of = (value & 0x8000u) != 0;
    return value;
}

/* d0-d3 /4,/5,/7 shift by imm8/cl (8-bit). */
inline uint8_t shl8(uint8_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    if (count >= 8) {
        cpu.cf = 0;
        value = 0;
    } else {
        cpu.cf = ((value << count) & 0x100u) != 0;
        value = trunc8(value << count);
    }
    cpu.zf = value == 0;
    cpu.sf = (value & 0x80u) != 0;
    cpu.of = ((value >> 7) & 1) != cpu.cf;
    return value;
}

inline uint8_t shr8(uint8_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    if (count >= 8) {
        cpu.cf = (count == 8) ? ((value >> 7) & 1) : 0;
        value = 0;
    } else {
        cpu.cf = ((value >> (count - 1)) & 1) != 0;
        value >>= count;
    }
    cpu.zf = value == 0;
    cpu.sf = (value & 0x80u) != 0;
    cpu.of = (value & 0x80u) != 0;
    return value;
}

inline uint8_t sar8(uint8_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    int8_t s = (int8_t)value;
    if (count >= 8) {
        cpu.cf = (s < 0) ? 1 : 0;
        s = (s < 0) ? -1 : 0;
    } else {
        cpu.cf = (s >> (count - 1)) & 1;
        s >>= count;
    }
    value = trunc8(s);
    cpu.zf = value == 0;
    cpu.sf = (value & 0x80u) != 0;
    cpu.of = 0;
    return value;
}

/* 0f af /r shrd r/m32, r32, imm8/cl: dst = (dst >> count) | (src << (32 - count)).
   Generic form (any register pair), unlike shrd32_eax_edx. CF = bit (count-1) of dst. */
inline uint32_t shrd32(uint32_t dst, uint32_t src, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return dst;
    cpu.cf = ((dst >> (count - 1)) & 1) != 0;
    uint32_t r = (dst >> count) | (src << (32 - count));
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80000000u) != 0;
    cpu.of = ((dst >> 31) ^ (r >> 31)) != 0;
    return r;
}

/* 0f bd /r bsr dst, src: dst = index of the most-significant set bit of src (0-based).
   If src == 0 the destination is undefined and ZF=1; otherwise ZF=0. */
inline void bsr32(uint32_t src, uint32_t &dst) {
    if (src == 0) {
        cpu.zf = 1;
        return;
    }
    cpu.zf = 0;
    unsigned idx = 31;
    while (((src >> idx) & 1) == 0)
        --idx;
    dst = idx;
}

/* Logical ops: CF/OF cleared, ZF/SF/PF from the result (flags_log* sets them). */
inline uint32_t and32(uint32_t a, uint32_t b) { uint32_t r = a & b; flags_log32(r); return r; }
inline uint32_t or32(uint32_t a, uint32_t b) { uint32_t r = a | b; flags_log32(r); return r; }
inline uint32_t xor32(uint32_t a, uint32_t b) { uint32_t r = a ^ b; flags_log32(r); return r; }
inline uint32_t not32(uint32_t v) { return ~v; }
inline uint16_t and16(uint16_t a, uint16_t b) { uint16_t r = trunc16(a & b); flags_log16(r); return r; }
inline uint16_t or16(uint16_t a, uint16_t b) { uint16_t r = trunc16(a | b); flags_log16(r); return r; }
inline uint16_t xor16(uint16_t a, uint16_t b) { uint16_t r = trunc16(a ^ b); flags_log16(r); return r; }
inline uint16_t not16(uint16_t v) { return trunc16(~v); }
inline uint8_t and8(uint8_t a, uint8_t b) { uint8_t r = trunc8(a & b); flags_log8(r); return r; }
inline uint8_t or8(uint8_t a, uint8_t b) { uint8_t r = trunc8(a | b); flags_log8(r); return r; }
inline uint8_t xor8(uint8_t a, uint8_t b) { uint8_t r = trunc8(a ^ b); flags_log8(r); return r; }
inline uint8_t not8(uint8_t v) { return trunc8(~v); }

/* 0f a5 /r shld r/m32, r32, imm8/cl: dst = (dst << count) | (src >> (32 - count)).
   Generic form (any register pair), unlike shld32_edx_eax. CF = the last bit shifted out. */
inline uint32_t shld32(uint32_t dst, uint32_t src, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return dst;
    cpu.cf = ((dst >> (32 - count)) & 1) != 0;
    uint32_t r = (dst << count) | (src >> (32 - count));
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80000000u) != 0;
    cpu.of = 0;
    return r;
}

/* 0f ad cdq: sign-extend EAX into EDX:EAX. */
inline void cdq32() { l_edx = (l_eax & 0x80000000u) ? 0xFFFFFFFFu : 0u; }

inline uint32_t neg32(uint32_t a) {
    uint32_t r = 0u - a;
    cpu.cf = a != 0;
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80000000u) != 0;
    cpu.of = a == 0x80000000u;
    return r;
}

inline uint32_t inc32(uint32_t a) {
    uint32_t r = a + 1u;
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80000000u) != 0;
    cpu.of = a == 0x7FFFFFFFu;
    return r;
}

inline uint32_t dec32(uint32_t a) {
    uint32_t r = a - 1u;
    cpu.zf = r == 0;
    cpu.sf = (r & 0x80000000u) != 0;
    cpu.of = a == 0x80000000u;
    return r;
}

inline uint8_t rol8(uint8_t value, unsigned count) {
    count &= 0x1F;
    if (count == 0)
        return value;
    value = static_cast<uint8_t>((value << count) | (value >> (8 - count)));
    cpu.cf = (value & 1) != 0;
    return value;
}

inline void div8_ax_cl(uint16_t &ax, uint16_t cx) {
    uint8_t divisor = static_cast<uint8_t>(cx);
    uint16_t quotient = ax / divisor;
    uint8_t remainder = static_cast<uint8_t>(ax % divisor);
    ax = static_cast<uint16_t>(quotient) |
         (static_cast<uint16_t>(remainder) << 8);
}

inline void div8_ax(uint16_t &ax, uint16_t divisor) {
    div8_ax_cl(ax, divisor);
}

inline void idiv8_ax(uint16_t &ax, uint16_t divisor) {
    int8_t d = static_cast<int8_t>(divisor);
    int16_t dividend = static_cast<int16_t>(ax);
    int16_t quotient = dividend / d;
    int16_t remainder = dividend % d;
    ax = static_cast<uint16_t>(static_cast<uint8_t>(static_cast<int8_t>(quotient))) |
         (static_cast<uint16_t>(static_cast<uint8_t>(static_cast<int8_t>(remainder))) << 8);
}

inline void mul8_ax(uint16_t &ax, uint16_t src) {
    ax = static_cast<uint16_t>(static_cast<uint8_t>(ax)) *
         static_cast<uint8_t>(src);
    cpu.cf = cpu.of = (ax & 0xFF00) != 0;
}

inline void imul8_ax(uint16_t &ax, uint16_t src) {
    ax = static_cast<uint16_t>(
        static_cast<int16_t>(static_cast<int8_t>(static_cast<uint8_t>(ax))) *
        static_cast<int8_t>(static_cast<uint8_t>(src)));
    /* CF/OF set when the sign-extended low byte does not hold the product. */
    cpu.cf = cpu.of = (int16_t)(uint16_t)(int8_t)(uint8_t)(ax & 0xFF) != (int16_t)ax;
}

inline void div16_dxax(uint16_t &dx, uint16_t &ax, uint16_t divisor) {
    uint32_t dividend = (static_cast<uint32_t>(dx) << 16) | ax;
    uint32_t quotient = dividend / divisor;
    uint32_t remainder = dividend % divisor;
    ax = static_cast<uint16_t>(quotient);
    dx = static_cast<uint16_t>(remainder);
}

inline void idiv16_dxax(uint16_t &dx, uint16_t &ax, uint16_t divisor) {
    int32_t dividend = static_cast<int32_t>(
        (static_cast<uint32_t>(dx) << 16) | ax);
    int16_t signed_divisor = static_cast<int16_t>(divisor);
    int32_t quotient = dividend / signed_divisor;
    int32_t remainder = dividend % signed_divisor;
    ax = static_cast<uint16_t>(quotient);
    dx = static_cast<uint16_t>(remainder);
}

inline void idiv32_dxax_bxcx(
    uint16_t &dx, uint16_t &ax, uint16_t bx, uint16_t cx) {
    int32_t dividend = static_cast<int32_t>(
        (static_cast<uint32_t>(dx) << 16) | ax);
    int32_t divisor = static_cast<int32_t>(
        (static_cast<uint32_t>(bx) << 16) | cx);
    int32_t quotient = dividend / divisor;
    int32_t remainder = dividend % divisor;
    ax = static_cast<uint16_t>(quotient);
    dx = static_cast<uint16_t>(remainder);
}

/* 66 f7 /7 idiv r/m32: edx:eax / divisor; quotient to eax, remainder to edx. */
inline void idiv32_edx_eax(uint32_t &edx, uint32_t &eax, uint32_t divisor) {
    int64_t dividend = static_cast<int64_t>(
        (static_cast<uint64_t>(edx) << 32) | eax);
    int32_t d = static_cast<int32_t>(divisor);
    int64_t quotient = dividend / d;
    int64_t remainder = dividend % d;
    eax = static_cast<uint32_t>(quotient);
    edx = static_cast<uint32_t>(remainder);
}

/* 66 f7 /6 div r/m32: edx:eax / divisor, unsigned; quotient to eax, remainder to edx. */
inline void div32_edx_eax(uint32_t &edx, uint32_t &eax, uint32_t divisor) {
    uint64_t dividend = (static_cast<uint64_t>(edx) << 32) | eax;
    uint64_t quotient = dividend / divisor;
    uint64_t remainder = dividend % divisor;
    eax = static_cast<uint32_t>(quotient);
    edx = static_cast<uint32_t>(remainder);
}

/* 66 f7 /5 imul r/m32 (one operand): edx:eax = eax * factor, signed. */
inline void imul32_edx_eax(uint32_t &edx, uint32_t &eax, uint32_t factor) {
    int64_t result = static_cast<int64_t>(static_cast<int32_t>(eax)) *
                     static_cast<int64_t>(static_cast<int32_t>(factor));
    eax = static_cast<uint32_t>(result);
    edx = static_cast<uint32_t>(static_cast<uint64_t>(result) >> 32);
    cpu.cf = cpu.of = (result != static_cast<int64_t>(static_cast<int32_t>(eax)));
}

/* 66 f7 /4 mul r/m32 (one operand): edx:eax = eax * src, unsigned. */
inline void mul32_edx_eax(uint32_t &edx, uint32_t &eax, uint32_t src) {
    uint64_t result = static_cast<uint64_t>(eax) * src;
    eax = static_cast<uint32_t>(result);
    edx = static_cast<uint32_t>(result >> 32);
    cpu.cf = cpu.of = (edx != 0);
}

inline void imul32_dxax_bxcx(
    uint16_t &dx, uint16_t &ax, uint16_t bx, uint16_t cx) {
    int32_t left = static_cast<int32_t>(
        (static_cast<uint32_t>(dx) << 16) | ax);
    int32_t right = static_cast<int32_t>(
        (static_cast<uint32_t>(bx) << 16) | cx);
    uint32_t result = static_cast<uint32_t>(
        static_cast<int64_t>(left) * static_cast<int64_t>(right));
    ax = static_cast<uint16_t>(result);
    dx = static_cast<uint16_t>(result >> 16);
}

/* 66 0f ac d0 0f shrd eax,edx,imm8 (count 15): eax = (eax >> count) | (edx << (32 - count)).
 * CF = the last bit shifted out of EAX; ZF/SF from the result. OF is undefined. */
inline void shrd32_eax_edx(uint32_t &eax, uint32_t edx, uint8_t count) {
    count &= 31;
    if (count == 0) {
        return;
    }
    cpu.cf = (eax >> (count - 1)) & 1;
    eax = (eax >> count) | (edx << (32 - count));
    cpu.zf = eax == 0;
    cpu.sf = (eax & 0x80000000u) != 0;
    cpu.of = 0;
}

/* 66 0f a4 c2 0f shld edx,eax,imm8 (count 15): edx = (edx << count) | (eax >> (32 - count)).
 * CF = the last bit shifted out of EDX; ZF/SF from the result. OF is undefined. */
inline void shld32_edx_eax(uint32_t &edx, uint32_t eax, uint8_t count) {
    count &= 31;
    if (count == 0) {
        return;
    }
    cpu.cf = (edx >> (32 - count)) & 1;
    edx = (edx << count) | (eax >> (32 - count));
    cpu.zf = edx == 0;
    cpu.sf = (edx & 0x80000000u) != 0;
    cpu.of = 0;
}

/* 0f ac d0 imm8 shrd ax,dx,imm8 (16-bit operands, no 66 prefix): ax = (ax >> count) | (dx << (16 - count)).
 * CF = the last bit shifted out of the AX:DX chain; ZF/SF from the result. OF is undefined. */
inline void shrd16_ax_dx(uint16_t &ax, uint16_t dx, uint8_t count) {
    count &= 31;
    if (count == 0) {
        return;
    }
    uint32_t concat = ((uint32_t)dx << 16) | ax;
    cpu.cf = (concat >> (count - 1)) & 1;
    ax = (uint16_t)(concat >> count);
    cpu.zf = ax == 0;
    cpu.sf = (ax & 0x8000) != 0;
    cpu.of = 0;
}

inline void rep_stosw(uint16_t es, uint16_t di, uint16_t ax, uint16_t cx) {
    int step = cpu.df * 2;
    while (cx != 0) {
        mem16(es, di) = ax;
        di = static_cast<uint16_t>(di + step);
        cx = static_cast<uint16_t>(cx - 1);
    }
    cpu.di.p.lo.w = di;
    cpu.cx.p.lo.w = cx;
}

/* rep stosw with the 0x67 (a32) prefix: ECX is the count and EDI is the index. Only the low word of EDI is modeled. */
inline void rep_stosd(uint16_t es, uint16_t di, uint32_t eax, uint16_t cx) {
    int step = cpu.df * 4;
    while (cx != 0) {
        mem32(es, di) = eax;
        di = static_cast<uint16_t>(di + step);
        cx = static_cast<uint16_t>(cx - 1);
    }
    cpu.di.p.lo.w = di;
    cpu.cx.p.lo.w = cx;
}

inline void rep_stosd32(uint16_t es, uint32_t edi, uint32_t eax, uint32_t ecx) {
    int step = cpu.df * 4;
    uint16_t di = static_cast<uint16_t>(edi);
    while (ecx != 0) {
        mem32(es, di) = eax;
        di = static_cast<uint16_t>(di + step);
        ecx = ecx - 1;
    }
    cpu.di.p.lo.w = di;
    cpu.cx.d = ecx;
}

inline void rep_movsw(uint16_t ds, uint16_t si, uint16_t es, uint16_t di, uint16_t cx) {
    int step = cpu.df * 2;
    while (cx != 0) {
        mem16(es, di) = static_cast<uint16_t>(mem16(ds, si));
        si = static_cast<uint16_t>(si + step);
        di = static_cast<uint16_t>(di + step);
        cx = static_cast<uint16_t>(cx - 1);
    }
    cpu.si.p.lo.w = si;
    cpu.di.p.lo.w = di;
    cpu.cx.p.lo.w = cx;
}

inline void rep_stosb32(uint16_t es, uint32_t edi, uint8_t al, uint32_t ecx) {
    const int step = cpu.df;
    uint16_t di = static_cast<uint16_t>(edi);
    while (ecx != 0) {
        mem8(es, di) = al;
        di = static_cast<uint16_t>(di + step);
        ecx = ecx - 1;
    }
}

inline void rep_stosw32(uint16_t es, uint16_t di, uint16_t ax, uint32_t ecx) {
    int step = cpu.df * 2;
    while (ecx != 0) {
        mem16(es, di) = ax;
        di = static_cast<uint16_t>(di + step);
        ecx = ecx - 1;
    }
    cpu.di.p.lo.w = di;
    cpu.cx.d = ecx;
}

/* rep movsd with the 0x67 (a32) prefix: ECX is the count and ESI and EDI are the
   indexes, all 32-bit (the 0x67 prefix widens the addressing), so the offsets go
   through fm32/host_ptr32 and the full registers are written back. The video blits
   (PMVG_MoveArea, nosym_2ee79/2eee3) walk EDI past 0xFFFF across the framebuffer. */
inline void rep_movsd32(uint16_t ds, uint32_t esi, uint16_t es, uint32_t edi, uint32_t ecx) {
    const int step = cpu.df * 4;
    while (ecx != 0) {
        fm32(es, edi) = static_cast<uint32_t>(fm32(ds, esi));
        esi = static_cast<uint32_t>(esi + step);
        edi = static_cast<uint32_t>(edi + step);
        ecx = ecx - 1;
    }
    cpu.si.d = esi;
    cpu.di.d = edi;
    cpu.cx.d = ecx;
}

inline void rep_stosb(uint16_t es, uint16_t di, uint8_t al, uint16_t cx) {
    int step = cpu.df;
    while (cx != 0) {
        mem8(es, di) = al;
        di = static_cast<uint16_t>(di + step);
        cx = static_cast<uint16_t>(cx - 1);
    }
    cpu.di.p.lo.w = di;
    cpu.cx.p.lo.w = cx;
}

inline void rep_movsb(uint16_t ds, uint16_t si, uint16_t es, uint16_t di, uint16_t cx) {
    int step = cpu.df;
    while (cx != 0) {
        mem8(es, di) = static_cast<uint8_t>(mem8(ds, si));
        si = static_cast<uint16_t>(si + step);
        di = static_cast<uint16_t>(di + step);
        cx = static_cast<uint16_t>(cx - 1);
    }
    cpu.si.p.lo.w = si;
    cpu.di.p.lo.w = di;
    cpu.cx.p.lo.w = cx;
}

/* movsb with the 0x67 (a32) prefix and a rep: CX is the count (operand size is
   still 16) but ESI and EDI are 32-bit indexes (the 0x67 prefix widens the
   addressing), so the offsets go through fm8/host_ptr32 and the full registers
   are written back. */
inline void rep_movsb_a32(uint16_t ds, uint32_t esi, uint16_t es, uint32_t edi, uint16_t cx) {
    const int step = cpu.df;
    while (cx != 0) {
        fm8(es, edi) = static_cast<uint8_t>(fm8(ds, esi));
        esi = static_cast<uint32_t>(esi + step);
        edi = static_cast<uint32_t>(edi + step);
        cx = static_cast<uint16_t>(cx - 1);
    }
    cpu.si.d = esi;
    cpu.di.d = edi;
    cpu.cx.p.lo.w = cx;
}

/* rep movsw in 32-bit mode (66 F3 A5): the operand is a word, the count is CX,
   and the indexes are 32-bit. cpu.df decides the direction, so a std'd rep movsw
   copies the block backwards (the WALL_320 insertion at module 0x6330). */
inline void rep_movsw_a32(uint16_t ds, uint32_t esi, uint16_t es, uint32_t edi, uint16_t cx) {
    const int step = cpu.df * 2;
    while (cx != 0) {
        fm16(es, edi) = static_cast<uint16_t>(fm16(ds, esi));
        esi = static_cast<uint32_t>(esi + step);
        edi = static_cast<uint32_t>(edi + step);
        cx = static_cast<uint16_t>(cx - 1);
    }
    cpu.si.d = esi;
    cpu.di.d = edi;
    cpu.cx.p.lo.w = cx;
}

inline void repe_cmpsb(uint16_t ds, uint16_t si, uint16_t es, uint16_t di, uint16_t cx) {
    int step = cpu.df;
    while (cx != 0) {
        uint8_t left = mem8(ds, si);
        uint8_t right = mem8(es, di);
        flags_sub8(left, right);
        si = static_cast<uint16_t>(si + step);
        di = static_cast<uint16_t>(di + step);
        cx = static_cast<uint16_t>(cx - 1);
        if (!cpu.zf)
            break;
    }
    cpu.si.p.lo.w = si;
    cpu.di.p.lo.w = di;
    cpu.cx.p.lo.w = cx;
}

inline void repne_scasb(uint16_t es, uint16_t di, uint8_t al, uint16_t cx) {
    int step = cpu.df;
    while (cx != 0) {
        flags_sub8(al, mem8(es, di));
        di = static_cast<uint16_t>(di + step);
        cx = static_cast<uint16_t>(cx - 1);
        if (cpu.zf)
            break;
    }
    cpu.di.p.lo.w = di;
    cpu.cx.p.lo.w = cx;
}

inline void repe_scasb(uint16_t es, uint16_t di, uint8_t al, uint16_t cx) {
    int step = cpu.df;
    while (cx != 0) {
        flags_sub8(al, mem8(es, di));
        di = static_cast<uint16_t>(di + step);
        cx = static_cast<uint16_t>(cx - 1);
        if (!cpu.zf)
            break;
    }
    cpu.di.p.lo.w = di;
    cpu.cx.p.lo.w = cx;
}

/* repne movs with the 0x67 (a32) prefix (f2 67 a4 / f2 67 a5): 32-bit indexes,
   CX low word count. movs does not write flags, so the repne early-exit test
   reads the ZF that was set before the loop (the EXE's odd-byte tail copy in
   nosym_3e9e9 sets ZF from the count's low bit before entering). */
inline void repne_movsb_a32(uint16_t ds, uint32_t esi, uint16_t es, uint32_t edi, uint16_t cx) {
    const int step = cpu.df;
    while (cx != 0) {
        fm8(es, edi) = static_cast<uint8_t>(fm8(ds, esi));
        esi = static_cast<uint32_t>(esi + step);
        edi = static_cast<uint32_t>(edi + step);
        cx = static_cast<uint16_t>(cx - 1);
        if (cpu.zf)
            break;
    }
    cpu.si.d = esi;
    cpu.di.d = edi;
    cpu.cx.p.lo.w = cx;
}

inline void repne_movsw_a32(uint16_t ds, uint32_t esi, uint16_t es, uint32_t edi, uint16_t cx) {
    const int step = cpu.df * 2;
    while (cx != 0) {
        fm16(es, edi) = static_cast<uint16_t>(fm16(ds, esi));
        esi = static_cast<uint32_t>(esi + step);
        edi = static_cast<uint32_t>(edi + step);
        cx = static_cast<uint16_t>(cx - 1);
        if (cpu.zf)
            break;
    }
    cpu.si.d = esi;
    cpu.di.d = edi;
    cpu.cx.p.lo.w = cx;
}
