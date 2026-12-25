#include "runtime.h"
#include "calls.h"
#include "platform.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

/* file 0x46F61  PMUtil LoadIFF256; the file/IFF work is done by the host
   (platform.h). Frame: enter 0x21a0,0 (bytes c8 a0 21 00); exit: leave /
   retf 0xc (bytes c9 ca 0c 00 at file 0x472BD), so the six word arguments at
   bp+6..bp+0x10 are discarded by the callee. A far pointer is pushed segment
   first and then offset, so bp+0xe/bp+0x10 is the file name.
   Proven from the body (file 0x46F61..0x472BD):
   - the name is copied into the frame at bp-0x100, then Assign (0x55B0:0x0BAB),
     Reset (0x4315B), IOResult (0x43D4C), Seek 0, SeekIFFBlock (0x4380B) with the
     id at DS:1BA4 (BMHD), BlockRead of two words whose bytes are swapped (BMHD
     width and height, big-endian) into bp-0x2118/bp-0x211a, RelSeek, then
     SeekIFFBlock with the id at DS:1BA8 (BODY);
   - 0x4701B..0x47038 clamp bp+0xc against the BMHD width and bp+0xa against the
     BMHD height, so bp+0xc is the requested width and bp+0xa the height;
   - 0x4707E..0x47091 computes the end pointer as bp+6 * bp+0xa (lcall
     0x55B0:0x0E09), the write pointer edi starts at 0 (bp-0x104/0x102 = 0) and
     es = bp+8, so the bitmap is written at bp+8:0 and bp+6 is the destination
     row stride, not an offset;
   - 0x470C7..0x470FB keeps the source row pitch (BMHD width) and the advance
     bp+6 - bp+0xc, and the decompression loop at 0x471A2..0x4725A is a
     ByteRun1 decoder (0..127 = copy n+1 literals, -1..-127 = repeat the next
     byte 1-n times) that fills bp+0xc bytes per row, skips the rest of the
     source row, and adds the stride advance between rows until edi reaches the
     end pointer. */
#define a_bp_6 mem16(l_ss, static_cast<uint16_t>(l_bp + 0x6))
#define a_bp_8 mem16(l_ss, static_cast<uint16_t>(l_bp + 0x8))
#define a_bp_a mem16(l_ss, static_cast<uint16_t>(l_bp + 0xa))
#define a_bp_c mem16(l_ss, static_cast<uint16_t>(l_bp + 0xc))
#define a_bp_e mem16(l_ss, static_cast<uint16_t>(l_bp + 0xe))
#define a_bp_10 mem16(l_ss, static_cast<uint16_t>(l_bp + 0x10))

FAR void LoadIFF256(void)
{
    enter(0x21a0);

    const uint16_t stride = a_bp_6;
    const uint16_t destination_seg = a_bp_8;
    const uint16_t height = a_bp_a;
    const uint16_t width = a_bp_c;
    const uint16_t name_off = a_bp_e;
    const uint16_t name_seg = a_bp_10;
    HostLoadIFF256(name_seg, name_off, width, height, destination_seg, stride);
    leave();
    ret_far(0xc);
    return; /* retf 0xc */
}

#undef a_bp_6
#undef a_bp_8
#undef a_bp_a
#undef a_bp_c
#undef a_bp_e
#undef a_bp_10
