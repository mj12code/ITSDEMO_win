#include "runtime.h"
#include "calls.h"
#include "platform.h"

#include <cstring>

/* file 0x43437  PMUtil BlockRead (win32 family); far, retf 0xC.
   Args: bp+6/+8 = count (longint), bp+A/+C = caller buffer far ptr,
   bp+E/+0x10 = file record far ptr.

   The EXE reads in chunks of at most 0x4000 (0x43497: cmp word [bp+0x8],0 /
   cmp word [bp+0x6],0x4000 / jna -> mov word [bp-0x2],0x4000), which is exactly
   the size of the transfer buffer triton_table allocates for DS:AB7C/AB7E
   (lifted/GoProtected.cpp). Each pass reads one chunk into that buffer through the
   Triton DOS parameter block (DS:AA76 -> MsDos at 0x43516), copies it to the
   caller's buffer at offset Transferred (Move32 at 0x43536), then subtracts the
   chunk from the count, adds it to Transferred, advances the record position and
   loops while the count is non-zero and the chunk was non-zero (0x43565..0x43575).

   Passing the whole count to the read instead (as an earlier draft did) overflowed
   the 0x4000 buffer by up to 0xC000 bytes into far_arena, which is where the PMVMM
   heap window lives: the whole-file reads of D1_COLT1.DAT (0x8000) and
   D1_TRNST.DAT / D1_ADDTB.DAT (0x10000) each wrote over the VMM page cache and
   destroyed the BSP tree the level data lives in, so nosym_323c4 walked garbage
   nodes forever.

   HostBlockRead stands in for the MsDos AH=3Fh read (it reads at the record's
   position and advances it), and the Move32 copy is done here because Move32
   (file 0x48D6C) is not lifted yet. A nil caller buffer segment means "leave the
   bytes in the transfer buffer" (0x43504 `mov ax,es / or ax,ax / jz`): that is how
   the PMVMM page-in path (nosym_3949a 0x39616) hands the compressed block to
   LZWUnpackBlock through DS:AB78/AB7A. */
FAR void BlockRead(void)
{
    CsGuard cs_guard(0x4984);
    enter(0x8);
    g.Transferred = 0;
    g.w_1b78 = 0;
    if (g.IOResVar != 0) { /* 0x43443: a pending IO error skips the read */
        leave();
        ret_far(12);
        return;
    }

    const uint16_t rec_seg = mem16(l_ss, static_cast<uint16_t>(l_bp + 0x10));
    const uint16_t rec_off = mem16(l_ss, static_cast<uint16_t>(l_bp + 0xE));
    uint8_t *const rec = host_ptr(rec_seg, rec_off);
    uint8_t *const staging = host_ptr(g.w_ab7e, g.RealOutBuff);

    uint16_t chunk = 0; /* [bp-0x2]: the chunk size, then the bytes actually read */
    for (;;) {
        /* 0x4344D / 0x4348F: bytes left in the record = |size| - position */
        const int32_t sz = static_cast<int32_t>(
            static_cast<uint32_t>(mem16(rec_seg, static_cast<uint16_t>(rec_off + 0x1C))) |
            (static_cast<uint32_t>(mem16(rec_seg, static_cast<uint16_t>(rec_off + 0x1E))) << 16));
        const uint32_t size = (sz < 0) ? static_cast<uint32_t>(-sz) : static_cast<uint32_t>(sz);
        const uint32_t pos =
            static_cast<uint32_t>(mem16(rec_seg, static_cast<uint16_t>(rec_off + 0x10))) |
            (static_cast<uint32_t>(mem16(rec_seg, static_cast<uint16_t>(rec_off + 0x12))) << 16);
        const uint32_t rem = size - pos;

        /* 0x43471: clamp the requested count to what the record still holds */
        uint32_t count =
            static_cast<uint32_t>(mem16(l_ss, static_cast<uint16_t>(l_bp + 0x6))) |
            (static_cast<uint32_t>(mem16(l_ss, static_cast<uint16_t>(l_bp + 0x8))) << 16);
        if (count > rem) {
            count = rem;
            mem16(l_ss, static_cast<uint16_t>(l_bp + 0x6)) = static_cast<uint16_t>(count);
            mem16(l_ss, static_cast<uint16_t>(l_bp + 0x8)) = static_cast<uint16_t>(count >> 16);
        }
        /* 0x4348F: chunk = min(count, 0x4000) */
        chunk = (count > 0x4000u) ? 0x4000u : static_cast<uint16_t>(count);

        /* 0x434AB: MsDos AH=3Fh into the transfer buffer. AX comes back with the
           number of bytes read, which becomes the length that is transferred. */
        uint32_t got = HostBlockRead(rec, staging, chunk);
        if (got > chunk)
            got = chunk;
        if (g.IOResVar != 0) { /* 0x434EE: the DOS call reported an error */
            leave();
            ret_far(12);
            return;
        }
        chunk = static_cast<uint16_t>(got);

        /* 0x434F4: Move32(OutBuff -> caller buffer + Transferred, chunk) */
        const uint16_t buf_seg = mem16(l_ss, static_cast<uint16_t>(l_bp + 0xC));
        if (buf_seg != 0 && chunk != 0) {
            const uint32_t transferred =
                static_cast<uint32_t>(g.Transferred) | (static_cast<uint32_t>(g.w_1b78) << 16);
            const uint32_t buf_off =
                static_cast<uint32_t>(mem16(l_ss, static_cast<uint16_t>(l_bp + 0xA))) + transferred;
            uint8_t *const dst = host_ptr32(buf_seg, buf_off);
            std::memcpy(dst, staging, chunk);
        }

        /* 0x4353A: count -= chunk and Transferred += chunk. The record position is
           advanced by HostBlockRead (the EXE does it at 0x4351C because its MsDos
           read does not touch Triton's record). */
        const uint32_t c = chunk;
        mem16(l_ss, static_cast<uint16_t>(l_bp + 0x6)) =
            sub16(mem16(l_ss, static_cast<uint16_t>(l_bp + 0x6)), static_cast<uint16_t>(c));
        mem16(l_ss, static_cast<uint16_t>(l_bp + 0x8)) =
            sbb16(mem16(l_ss, static_cast<uint16_t>(l_bp + 0x8)), 0);
        g.Transferred = add16(g.Transferred, static_cast<uint16_t>(c));
        g.w_1b78 = adc16(g.w_1b78, 0);

        /* 0x43553: loop while the count is non-zero and a chunk actually moved */
        const uint16_t cnt_lo = mem16(l_ss, static_cast<uint16_t>(l_bp + 0x6));
        const uint16_t cnt_hi = mem16(l_ss, static_cast<uint16_t>(l_bp + 0x8));
        if (cnt_hi != 0 || cnt_lo != 0) {
            if (chunk != 0)
                continue;
        }
        break;
    }
    leave();
    ret_far(12);
    return; /* retf 0xC */
}
