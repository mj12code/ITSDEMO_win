#include "runtime.h"
#include "calls.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

/* DOS block allocator (the INT 21h AH=48h / AH=49h pair the EXE calls through
   its Triton malloc at 4906C). Blocks come from far_arena and sel_base maps
   their selectors: the entry run asks for 721 KB of live blocks (the largest is
   the 224 KB VMM buffer), which does not fit under 1 MB next to the 397 KB
   image. Selectors start at 0xAA00, above the PMVMM window handles
   (kVmmWinFirst..kVmmWinLast = 0x6A00..0xA9FF, see GoProtected.cpp) and above
   every segment the loader gave the program (0x0810..0x57BC). Each selector
   also gets a Triton descriptor at (sel & 0xFFF8) in the GDT image named by
   DS:AA8E, because GetAdr/GetSegLen read those words for heap selectors too
   (LZWBlockRead/Write, CreateMiscTables, SaveIFF256). */
constexpr uint32_t kFarSize = 16u << 20;
/* Heap selectors start at 0xAB00: above the PMVMM window handles
   (kVmmWinFirst..kVmmWinLast = 0x6A00..0xA9FF) and above every segment the
   loader gave the program (0x0810..0x57BC), and clear of the Triton heap block
   table at DS:AB00 (a heap selector of 0xAA00 would put its GDT descriptor at
   DS:AB00, on top of that table). */
constexpr uint16_t kSelFirst = 0xAB00;
/* Handles step by 8, the EXE's SelectorInc (GoProtected sets DS:ABCE = 8 and the
   GetNewSeg pool hands out SelectorInc*block + DS:AA74). SetSeg/GetAdr/GetSegLen
   index the segment table at DS:AA8E by the RAW handle, and every record is 8
   bytes, so consecutive handles would share one record: GetAdr(0, sel) for the
   224 KB misc-table block read a neighbour's bytes, returned a base inside the
   DOS heap, and the color-mix-table read (VT_LoadColorMixTable -> Memory ->
   BlockRead) landed on the camera-point blocks. */
constexpr uint16_t kSelInc = 8;

struct Block {
    uint32_t start;
    uint32_t size;
    uint16_t sel;
    bool used;
};

std::vector<Block> blocks;
uint32_t heap_next = 0;  /* the unused bump area above the list */
uint16_t next_sel = kSelFirst;

}  // namespace

/* Claim a fixed arena window [start, start+bytes) so no later GetDOSMem can be
   handed memory from it. The PMVMM heap block must sit at the linear base
   InitDOSHeapManager computes (file 0x420DD: a1bc:a1be = the last MemList entry's
   base + MemSize - the 0x4000-aligned free size), and InitVMM's page cache spans
   a1c4 = MemSize/0x4000 blocks of 0x4000 from that base, i.e. the whole window.
   The swap-page loader (nosym_3949a) writes pages at page*0x4000 + a1bc:a1be with
   no allocation, so the window has to be USED (sel 0: never freed, never
   first-fitted, never absorbed by a resize) or the heap blocks land on top of the
   pages (the LZW dictionary and the VMM block table both did, clobbering page 0). */
void DosMemReserveAt(uint32_t start, uint32_t bytes)
{
    blocks.push_back({start, (bytes + 15u) & ~15u, 0, true});
    if (start + bytes > heap_next)
        heap_next = start + bytes;
}

namespace {

/* Triton descriptor for a heap selector, written into the GDT image named by
   DS:AA8E at (sel & 0xFFF8) (the same table SetSeg/GetAdr/GetSegLen use).
   Byte granularity (entry+6 bit 7 clear) so GetSegLen's lsl emulation returns
   the exact block size; base = far_arena offset split over entry+2/+4/+7.
   entry+5 bit 0 = present (the Triton SetSeg path mirrors base bits 16-23
   here too; the host decoders only test bit 0). */
void set_heap_desc(uint16_t sel, uint32_t base, uint32_t size, bool present)
{
    if (g.w_aa8e == 0)
        return;
    seg_record_note(g.w_aa8e, static_cast<uint32_t>(sel & 0xFFF8u));
    uint8_t *e = host_ptr32(g.w_aa8e, static_cast<uint32_t>(sel & 0xFFF8u));
    const uint32_t limit = size - 1;
    *reinterpret_cast<uint16_t *>(e + 0) = static_cast<uint16_t>(limit);
    *reinterpret_cast<uint16_t *>(e + 2) = static_cast<uint16_t>(base);
    e[4] = static_cast<uint8_t>(base >> 16);
    e[5] = present ? 0x93 : 0x00;
    e[6] = static_cast<uint8_t>(limit >> 16);
    e[7] = static_cast<uint8_t>(base >> 24);
}

}  // namespace

uint16_t DosMemAllocSeg(uint32_t bytes)
{
    const uint32_t size = (bytes + 15u) & ~15u;
    if (size == 0 || size > kFarSize)
        return 0;

    if (next_sel == 0)  /* wrapped into the program's own segments */
        return 0;

    /* first fit in a freed block. No reference may outlive the split's push_back:
       a reallocation would leave it dangling. */
    for (size_t i = 0; i < blocks.size(); ++i) {
        if (blocks[i].used || blocks[i].size < size)
            continue;
        const bool split = blocks[i].size > size;
        const uint32_t rem_start = blocks[i].start + size;
        const uint32_t rem_size = blocks[i].size - size;
        blocks[i].size = size;
        blocks[i].used = true;
        if (blocks[i].sel == 0) {  /* a remainder block needs a selector of its own */
            blocks[i].sel = next_sel;
            next_sel = static_cast<uint16_t>(next_sel + kSelInc);
        }
        if (split)
            blocks.push_back({rem_start, rem_size, 0, false});
        sel_base[blocks[i].sel] = blocks[i].start;
        set_heap_desc(blocks[i].sel, blocks[i].start, blocks[i].size, true);
        return blocks[i].sel;
    }

    if (heap_next + size > kFarSize) {
        uint32_t free_total = 0, largest = 0;
        for (const Block &b : blocks) {
            if (b.used)
                continue;
            free_total += b.size;
            if (b.size > largest)
                largest = b.size;
        }
        return 0;
    }
    const uint16_t sel = next_sel;
    next_sel = static_cast<uint16_t>(next_sel + kSelInc);
    const uint32_t start = heap_next;
    blocks.push_back({start, size, sel, true});
    heap_next += size;
    sel_base[sel] = start;
    set_heap_desc(sel, start, size, true);
    return sel;
}

void DosMemFreeSeg(uint16_t sel)
{
    if (sel == 0)
        return;
    for (size_t i = 0; i < blocks.size(); ++i) {
        Block &b = blocks[i];
        if (b.sel != sel || !b.used)
            continue;
        b.used = false;
        sel_base[b.sel] = kSelNone;
        set_heap_desc(b.sel, 0, 1, false);
        b.sel = 0;  /* the handle goes back to the pool; its table record is cleared */
        /* coalesce with the adjacent free block so the big blocks the game
           re-allocates (the 224 KB VMM buffer) still fit */
        for (size_t j = 0; j < blocks.size(); ++j) {
            Block &o = blocks[j];
            if (j == i || o.used || o.start + o.size != b.start)
                continue;
            o.size += b.size;
            b.size = 0;
            b.sel = 0;
            break;
        }
        return;
    }
}

/* The EXE's GetDOSMem grows/shrinks the block its pointer variable already holds
   (and frees it when the requested size is 0). Shrink and extend-into-the-next-
   free-block are in place; a real grow copies into a fresh block and frees the
   old one, keeping the same selector so callers' saved pointers stay valid. */
uint16_t DosMemResizeSeg(uint16_t sel, uint32_t bytes)
{
    const uint32_t size = (bytes + 15u) & ~15u;
    for (size_t i = 0; i < blocks.size(); ++i) {
        if (blocks[i].sel != sel || !blocks[i].used)
            continue;
        const uint32_t start = blocks[i].start;
        const uint32_t old_size = blocks[i].size;
        if (size == 0) {
            DosMemFreeSeg(sel);
            return sel;
        }
        if (size <= old_size) {
            blocks[i].size = size;
            set_heap_desc(sel, start, size, true);
            return sel;
        }
        for (size_t j = 0; j < blocks.size(); ++j) {
            if (j == i || blocks[j].used || blocks[j].start != start + old_size)
                continue;
            const uint32_t room = old_size + blocks[j].size;
            if (room < size)
                break;
            const uint32_t rem_start = start + size;
            const uint32_t rem_size = room - size;
            blocks[i].size = size;
            if (rem_size != 0) {
                blocks[j].start = rem_start;
                blocks[j].size = rem_size;
            } else {
                blocks.erase(blocks.begin() + static_cast<long>(j));
            }
            set_heap_desc(sel, start, size, true);
            return sel;
        }
        const uint16_t fresh = DosMemAllocSeg(bytes);
        if (fresh == 0)
            return 0;
        const uint32_t fresh_start = sel_base[fresh];
        std::memcpy(host_ptr32(fresh, 0), host_ptr32(sel, 0), old_size);
        /* the old block goes back to the free list and the fresh entry is retired;
           the new range is re-registered under the original selector so the
           caller's saved pointer stays valid */
        blocks[i].used = false;
        blocks[i].sel = 0;
        sel_base[sel] = kSelNone;
        set_heap_desc(sel, 0, 1, false);
        for (size_t j = 0; j < blocks.size(); ++j) {
            if (blocks[j].sel != fresh || !blocks[j].used)
                continue;
            blocks.erase(blocks.begin() + static_cast<long>(j));
            break;
        }
        sel_base[sel] = fresh_start;
        blocks.push_back({fresh_start, size, sel, true});
        set_heap_desc(sel, fresh_start, size, true);
        sel_base[fresh] = kSelNone;
        return sel;
    }
    return 0;  /* selector unknown: caller falls back to a plain allocation */
}

/* Args: size dword at bp+6 (low) and bp+8 (high); the far pointer of the caller's
   pointer variable at bp+0xa (offset) and bp+0xc (segment). The EXE body (PMUtil
   4984:00E6, file 0x41826, enter 0x1c / retf 8) rounds the size up to 16 bytes
   (sub 1 / or 0xf / add 1), calls GetNewSeg for a fresh selector, walks the PMUtil
   free-node chain (w_a942) and links the block. It NEVER reuses the block the
   variable already holds: the only reads of the variable are to overwrite it, and
   a zero size just nils it. Growing/shrinking an existing block is ResizeDOSMem's
   job (file 0x41E4C, which nil-checks the variable and calls GetDOSMem /
   ShrinkDOSMem / FreeDOSMem). Resizing here instead (as an earlier draft did) hands
   every caller the same block: AddVMMFile's pool variable is an uninitialised
   local, so each swap file's record pool was resized into the previous file's pool
   (all of D1_S000's neighbours shared selector AB75), which corrupted the block
   lists nosym_3949a walks. AL is the success byte (1 on success, 0 when the
   allocation failed; the pointer is zeroed either way). */
FAR void GetDOSMem(void)
{
    enter(0);
    const uint32_t bytes =
        static_cast<uint32_t>(mem16(l_ss, static_cast<uint16_t>(l_bp + 0x6))) |
        (static_cast<uint32_t>(
             mem16(l_ss, static_cast<uint16_t>(l_bp + 0x8)))
         << 16);
    const uint16_t var_off = mem16(l_ss, static_cast<uint16_t>(l_bp + 0xa));
    const uint16_t var_seg = mem16(l_ss, static_cast<uint16_t>(l_bp + 0xc));
    if (bytes == 0) {  /* the EXE nils the variable and reports success */
        mem16(var_seg, var_off) = 0;
        mem16(var_seg, static_cast<uint16_t>(var_off + 2)) = 0;
        l_al = 1;
        leave();
        ret_far(8);
        return; /* retf 8 */
    }
    const uint16_t seg = DosMemAllocSeg(bytes);

    mem16(var_seg, var_off) = 0;
    mem16(var_seg, static_cast<uint16_t>(var_off + 2)) = seg;
    l_al = seg == 0 ? 0 : 1;
    leave();
    ret_far(8);
    return; /* retf 8 */
}
