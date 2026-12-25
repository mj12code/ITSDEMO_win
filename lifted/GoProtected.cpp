#include "runtime.h"
#include "calls.h"

#include <cstring>

/* file 0x4A5AD  drop; span 3311 bytes. */
/* Proven (disasm 0x4A5AD..0x4AB5C): when OSMode (DS:1BC4) is below 2, SelectorInc
   (DS:2172) = 8 and word DS:A93A + 2*i = i << 3 for i = 0..0x9D. The EXE then
   allocates its segment tables through its own DOS malloc (near call 0x4906C =
   int 0x21 AH=0x48): a 0x100-byte pool bitmap at DS:ABCE/ABD0 (zeroed), a
   0x44E8-byte GDT image at DS:AA8C/AA8E (zeroed, mirrored at DS:AA90/AA92), a
   0x800-byte IDT image at DS:AA94/AA96, and a 0x4000-byte output buffer at
   DS:AB7C/AB7E. DS:AA74 (the window-handle base) is never written inside the
   unpacked image; the Triton bootstrap outside it sets it. */
/* unknown: the call to unpacked 0x49A6C and the jump to 0x4AFD7 on that path; the OSMode >= 2 path (int 0x31 results). */

namespace {

/* Host stand-in for the EXE's DOS malloc: allocate from far_arena and store the
   (0, selector) far pointer into the two g words at off/off+2 (the EXE's DS is
   kDataSeg there; cpu.ds need not be at this call site, so write g directly). */
void triton_table(uint16_t off, uint32_t bytes, bool zero)
{
    const uint16_t sel = DosMemAllocSeg(bytes);
    *(uint16_t *)((uint8_t *)&g + off) = 0;
    *(uint16_t *)((uint8_t *)&g + off + 2) = sel;
    if (zero && sel != 0)
        std::memset(host_ptr32(sel, 0), 0, bytes);
}

}  // namespace

FAR void GoProtected(void)
{
    /* Host tables stand in for both the OSMode<2 Triton path and the
       OSMode>=2 DPMI path (INT 31h AX=0000/0003), which this body does not run. */
    {
        g.SelectorInc = 8;
        for (uint16_t i = 0; i <= 0x9D; i++) {
            *(uint16_t *)((uint8_t *)&g + 0xA93A + i * 2) = (uint16_t)(i << 3);
        }
        /* Host glue: the segment tables the lifted Triton primitives need.
           The GDT block is sized kVmmLdtSize (not the EXE's 0x44E8) so window
           handles AA74 + SelectorInc*block index their 8-byte descriptor at
           (handle & 0xFFF8) directly; AA74 = kVmmWinFirst keeps handles
           (0x6A00..0xA9F8) clear of the program's own segments (0x0810..0x57BC)
           and of the heap selectors (kSelFirst = 0xAA00, see GetDOSMem.cpp). */
        triton_table(0xabce, 0x100, true);      /* pool bitmap (GetNewSeg/FreeSeg) */
        triton_table(0xaa8c, kVmmLdtSize, true); /* GDT image (SetSeg/GetAdr) */
        /* Host stand-in for the GDT entries the Triton bootstrap (outside the
           unpacked image) writes for the program's own segments. GetSegAdr
           (5007:0F91) indexes the image by the RAW selector (base bytes at
           si+2 / si+4 / si+7), so the descriptors for the segments the DPMI
           host gave the program (CS=0810, runtime 55B0, DS=57BC, SS=62ED)
           must live at the raw offset; base = seg<<4 (the arena paragraph
           model). Do NOT mirror at (sel & 0xFFF8): for the unaligned 0x57BC
           and 0x62ED that mirror overlaps the raw entry and corrupts it. */
        {
            uint8_t *gdt = host_ptr32(g.w_aa8e, 0);
            for (uint16_t sel : kProgSegs) {
                const uint32_t base = static_cast<uint32_t>(sel) << 4;
                uint8_t desc[8] = { 0xFF, 0xFF, static_cast<uint8_t>(base),
                                    static_cast<uint8_t>(base >> 8), static_cast<uint8_t>(base >> 16),
                                    0x92, 0x0F, static_cast<uint8_t>(base >> 24) };
                std::memcpy(gdt + sel, desc, 8);
            }
        }
        g.OldGDT = g.GDT;   /* OldGDT mirrors GDT (EXE: mov [0xaa90]/[0xaa92]) */
        g.w_aa92 = g.w_aa8e;
        triton_table(0xab7c, 0x4000, false);    /* output buffer (BlockWrite/Rewrite) */
        /* DS:AB78/AB7A is the protected-mode far pointer to that same buffer; the EXE
           fills it in the PM bootstrap (unpacked 0x49AD0, which nothing inside the
           image calls). BlockRead stages every read through DS:AB7C/AB7E and
           LZWUnpackBlock reads the staged bytes through DS:AB78/AB7A, so both pairs
           have to name one buffer. */
        g.OutBuff = g.RealOutBuff;
        g.w_ab7a = g.w_ab7e;
        /* DS:AB86/AB88 (RealDMAPtr) and DS:AB8A/AB8C (DMAPtr) name the
           0x2000-byte mixer PCM buffer. The EXE kernel init sets RealDMAPtr
           (file 0x4A672: push ds:AB86, 0x2000, ds:B0BE; call 5007:9133 - not
           lifted) and the PM bootstrap copies it to DMAPtr with the DMA-window
           selector (file 0x49C86: DMAPtr := [AB86], w_ab8c := [A968]). The
           mixer writes samples through DMAPtr (nosym_412a6 `mov es,[0xab8c]`)
           and Mix start fills it (nosym_40cf3 Fill32 at ds:AB8A), so both
           pairs must name one host buffer. */
        triton_table(0xab86, 0x2000, true);    /* PCM buffer (zeroed = silence) */
        g.DMAPtr = g.RealDMAPtr;
        g.w_ab8c = g.w_ab88;
        g.w_aa74 = kVmmWinFirst;

        /* Host stand-in for the PMUtil heap-init function (file 0x47DAB, not
           lifted): seed the heap globals and the heap block table (DS:MemList
           @ AAB0) so the lifted InitVMM's MaximumHeapSize/InitDOSHeapManager
           chain works.
           Proven layout (heap-init disasm tmp/disasm_0x47D80/DFD/EDC +
           InitDOSHeapManager reading DS:(AAB0 + 8*(AntMemBlock-1))): entry i =
           { base32 (words +0/+2), size32 (words +4/+6) }; free = (size - 0x10)
           & ~0xF; MemSize (A7A2/A7A4) = free of the LAST entry; MemBase:w_a7a0
           (A79E/A7A0) = entry 0's base words (DOSMemAvail's block-list head).
           The base is a 32-bit FLAT linear address: InitDOSHeapManager adds
           MemSize to it with 32-bit arithmetic, and the paging path
           (nosym_3949a -> Memory -> SetSeg/nosym_392d0) writes it into the LDT
           entry as a 32-bit base (the 0x80 granularity flag supports bases
           >= 1 MB), so it is a far_arena linear.
           InitVMM (tmp/disasm_0x39AAA_0x13D.lst): a1c4 = MemSize/0x4000 capped
           at 0x1000, GetDOSMem(a1b8, a1c4<<3) = the VMM block table (8 bytes
           per 0x4000 block); InitDOSHeapManager sets VMMSize (a1c6:a1c8) =
           (MemSize - MemUsed) aligned to 0x4000, and file 0x39B87 halts with
           Halt(1) unless VMMSize >= 0x80000. The arena is a circular cache of
           0x4000 blocks (nosym_396ff bumps a cursor that wraps at a1c4); the
           .32 megafile entries total ~320 KB, so 4 MB (0x100 blocks) leaves
           headroom. Place it above the triton_table blocks (bitmap 0x100 + GDT
           0x10000 + buffer 0x4000 = 0x10100 bytes from the arena start) and
           reserve it so later GetDOSMem blocks cannot overlap it. */
        constexpr uint32_t kVmmHeapBase = 0x20000;
        constexpr uint32_t kVmmHeapSize = 0x400000;
        DosMemReserveAt(kVmmHeapBase, kVmmHeapSize);
        /* GDT entry 6 (selector 0x0030, DS:A946) is the game's video segment: the
           PMVG_* blits (PMVG_MoveArea, nosym_2ee79/2eee3) write the framebuffer
           through ES=DS:A946. The Triton bootstrap (outside the image) would point
           it at the VGA aperture; the host maps it to a reserved far_arena window
           just above the VMM heap (640x480 = 0x4B000, rounded up to 1 MB). The
           reservation keeps the DOS-block bump allocator from handing it out, and
           the descriptor makes ldt_shadow_base(0x0030) resolve it in host_ptr32. */
        {
            constexpr uint32_t kVideoBase = kVmmHeapBase + kVmmHeapSize;  /* 0x420000 */
            constexpr uint32_t kVideoSize = 0x100000;
            DosMemReserveAt(kVideoBase, kVideoSize);
            uint8_t *gdt = host_ptr32(g.w_aa8e, 0);
            const uint8_t desc[8] = { 0xFF, 0xFF, static_cast<uint8_t>(kVideoBase),
                                      static_cast<uint8_t>(kVideoBase >> 8), static_cast<uint8_t>(kVideoBase >> 16),
                                      0x92, 0x0F, static_cast<uint8_t>(kVideoBase >> 24) };
            std::memcpy(gdt + 0x30, desc, 8);
        }
        uint16_t *memlist = reinterpret_cast<uint16_t *>((uint8_t *)&g + 0xaab0);
        memlist[0] = (uint16_t)kVmmHeapBase;             /* entry 0 base32 (flat linear) */
        memlist[1] = (uint16_t)(kVmmHeapBase >> 16);
        memlist[2] = (uint16_t)(kVmmHeapSize + 0x10);    /* entry 0 size32; free = size - 0x10 */
        memlist[3] = (uint16_t)((kVmmHeapSize + 0x10) >> 16);
        g.MemBase = memlist[0];
        g.w_a7a0 = memlist[1];
        g.AntMemBlock = 1;
        g.MemSize = (uint16_t)kVmmHeapSize;              /* free size of the last entry */
        g.w_a7a4 = (uint16_t)(kVmmHeapSize >> 16);
        g.MemUsed = 0;
        g.w_a7a8 = 0;

        /* Host stand-in for the trig-table installer (PMUtil file 0x46EAD, called
           from the unlifted heap-init island at file 0x47DAB): GetNewSeg +
           GetAdr(CS,0x4d6c/0x4f6c) + SetSeg aliased two segment handles onto the
           static sine/cosine tables inside the PMUtil unit and stored them in
           DS:Sin32767/w_a798 and DS:Cos32767/w_a79c (far pointers (0,sel)).
           RotateRoom/nosym_9371 read [w_a798:si] and [w_a798:si+0x200] with
           si <= 0x7ff, so the sin block needs 0xa00 bytes; the image table is a
           1024-word Q15 sine whose first 0x100 words are duplicated at +0x400
           (file 0x464AC), and the cos table is the same data shifted 0x200
           (file 0x466AC). The tables live in the arena (image), but the host
           decodes LDT-shadow bases as far_arena-relative, so copy them into
           heap blocks and point the handles there. */
        {
            const uint16_t sin_sel = DosMemAllocSeg(0xa00);
            const uint16_t cos_sel = DosMemAllocSeg(0xa00);
            std::memcpy(host_ptr32(sin_sel, 0), arena + 0x8100 + 0x464AC, 0xa00);
            std::memcpy(host_ptr32(cos_sel, 0), arena + 0x8100 + 0x466AC, 0xa00);
            g.Sin32767 = 0;
            g.w_a798 = sin_sel;
            g.Cos32767 = 0;
            g.w_a79c = cos_sel;
        }
        /* Host glue: the env block GetEnv (4984:2A2E) scans at DS:AAA4/AAA6
           (far ptr w_aaa6:Env). The Triton bootstrap normally seeds it; the
           SB_Driver ctor (3D18:04A9) queries "BLASTER" and parses the value's
           key chars (A hex -> port, P/I/D/H decimal -> +0x16/18/1A/1C). */
        {
            triton_table(0xAAA4, 0x100, true);
            static const char kBlaster[] = "BLASTER=A220 I5 D1 H5 P330 T6";
            std::memcpy(host_ptr32(g.w_aaa6, 0), kBlaster, sizeof kBlaster);
            /* the zeroed byte after the string is the block terminator */
        }
    }

    /* The GoProtected body falls through (file 0x4AFD2: mov ax,0x901 / int 0x31,
       a DPMI call the host does not model) into the startup-proc chain entry
       nosym_4afd7 (file 0x4AFD7): kernel init, int 0x34..0x3F vectors, then a
       retf dispatch to each AddStartupProc entry (DS:AB8E, count DS:1F52; the
       three registrations come from nosym_1f611/nosym_4172e/nosym_47f48 during
       unit init, before this call). */
    /* Host stand-in for the Triton bootstrap's unit registration (EXE-side:
       file 0x4A079, called from the bootstrap outside the unpacked image; it
       seeds DS:A974..A97C/AE7E/AE80 and copies the unit table DS:ABFA into the
       sentinel tables). The chain runner matches each startup proc's unit code
       segment (entry word0) against DS:AC08[0..15] and pushes the runtime CS
       from DS:AD08[i] as the proc's CS. Seed the three unit code segments that
       register startup procs (nosym_47f48 4984:666B, nosym_4172e 4528:450D,
       nosym_1f611 274B:0232); a unit's code segment is its runtime CS (CsGuard
       values), so seg==CS for each. 0xFFFF fills never match. */
    /* Seed DataFileName (DS:A898) with the program path, as the win32 host
       reports it (the GoProtected bootstrap at file 0x4A5AD reads the PSP
       command line via DOS 62h/[DTA:2Ch] and assigns ParamStr(0) to
       DataFileName at 55B0:F38). nosym_43c94 then copies DataFileName ->
       LoadPath (DS:A31C) - 55B0:F38 takes dest = the second-pushed arg - and
       truncates LoadPath to the directory (strip until ':' or '\'), so the
       megafile index loader nosym_43e47 opens the self-archiving ITSDEMO.EXE
       while the .32 module loads use the "G:\" base. */
    {
        static const char prog[] = "G:\\ITSDEMO.EXE";
        uint8_t *dfn = reinterpret_cast<uint8_t *>(reinterpret_cast<uint8_t *>(&g) + 0xA898);
        dfn[0] = static_cast<uint8_t>(sizeof(prog) - 1);
        std::memcpy(dfn + 1, prog, sizeof(prog) - 1);
    }
    {
        const uint16_t units[4] = { 0x4984, 0x4528, 0x274B, 0x422F };
        uint16_t *sent_off = reinterpret_cast<uint16_t *>(reinterpret_cast<uint8_t *>(&g) + 0xAC08);
        uint16_t *sent_seg = reinterpret_cast<uint16_t *>(reinterpret_cast<uint8_t *>(&g) + 0xAD08);
        for (int i = 0; i < 16; i++) {
            sent_off[i] = (i < 4) ? units[i] : 0xFFFF;
            sent_seg[i] = (i < 4) ? units[i] : 0xFFFF;
        }
    }
    nosym_4afd7();
}
