#include "runtime.h"
#include "calls.h"

/* file 0x44B59  PMUtil Value (win32 family, handwritten); far, retf 4.
   The frame is enter 0x20A, 0 (bytes c8 0a 02 00); the end is leave, retf 4
   (bytes c9 ca 04 00 at file 0x44BD4). The one far pointer argument is the
   Pascal string at bp+6 (offset) and bp+8 (segment); the result is the
   longint in DX:AX. The body copies the string to the local at bp-0x104 and
   calls 55B0:1F07, which skips leading blanks, runs the number parser near
   55B0:1ACE (optional sign, '$' for hex, digits into the 32 bit DX:AX) and
   stores into the word at bp-0x10a how many bytes were consumed: zero when
   the whole string was consumed (the value is kept), otherwise the value is
   forced to zero. When that word is positive the body runs 55B0:0F5C
   Copy(local, 1, consumed-1) into bp-0x20a and parses that once more, so a
   trailing garbage character is dropped and the number before it is kept.
   The frame-only body returned zero, which made the NSEQUENCES count of the
   TSA file read as zero. */
static void value_parse(uint8_t *s, uint32_t &value, uint16_t &consumed)
{
    /* 55B0:1F07 head: blank skip, then the near parser at 55B0:1ACE */
    int len = s[0];
    int q = 1;
    while (q <= len && s[q] == ' ') {
        ++q;
    }
    bool neg = false;
    if (q <= len && (s[q] == '+' || s[q] == '-')) {
        neg = (s[q] == '-');
        ++q;
    }
    bool hex = (q <= len && s[q] == '$');
    if (hex) {
        ++q;
    }
    uint32_t acc = 0;
    bool err = false;
    int digits = 0;
    while (q <= len) {
        uint8_t c = s[q];
        int d;
        if (c >= '0' && c <= '9') {
            d = c - '0';
        } else if (hex && c >= 'a' && c <= 'f') {
            d = c - 'a' + 10;
        } else if (hex && c >= 'A' && c <= 'F') {
            d = c - 'A' + 10;
        } else {
            break;
        }
        if (hex) {
            if (acc & 0xF0000000u) {
                err = true; /* the shl loop carried out of DX:AX */
                break;
            }
            acc = (acc << 4) | (uint32_t)d;
        } else {
            if (acc & 0xF0000000u) {
                err = true; /* test dh,0xF0 before the *10 shifts */
                break;
            }
            acc = acc * 10u + (uint32_t)d;
        }
        ++q;
        ++digits;
    }
    if (neg && acc != 0) {
        if (acc > 0x7FFFFFFFu) {
            err = true; /* the neg overflow check at 55B0:1A60 */
        }
        acc = (uint32_t)(0u - acc);
    }
    if (err || q <= len) {
        /* parser stopped early or failed: 55B0:1F07 reports the consumed
           byte count (length byte included) and forces the value to zero */
        value = 0;
        consumed = (uint16_t)q;
    } else {
        value = acc;
        consumed = 0;
    }
}
FAR void Value(void)
{
    enter(0x20A);
    uint8_t *arg = host_ptr(mem16(l_ss, (uint16_t)(l_bp + 8)), mem16(l_ss, (uint16_t)(l_bp + 6)));
    uint8_t *loc = host_ptr(l_ss, (uint16_t)(l_bp - 0x104));
    loc[0] = arg[0];
    for (int i = 0; i < (int)arg[0]; ++i) {
        loc[1 + i] = arg[1 + i];
    }
    uint32_t value = 0;
    uint16_t consumed = 0;
    value_parse(loc, value, consumed);
    if (consumed > 0) {
        /* 55B0:0F5C Copy(loc, 1, consumed-1) into bp-0x20a, then parse again */
        uint8_t *loc2 = host_ptr(l_ss, (uint16_t)(l_bp - 0x20A));
        int cnt = (int)consumed - 1;
        if (cnt > (int)loc[0]) {
            cnt = (int)loc[0];
        }
        if (cnt < 0) {
            cnt = 0;
        }
        loc2[0] = (uint8_t)cnt;
        for (int i = 0; i < cnt; ++i) {
            loc2[1 + i] = loc[1 + i];
        }
        value_parse(loc2, value, consumed);
    }
    l_ax = (uint16_t)(value & 0xFFFFu);
    l_dx = (uint16_t)(value >> 16);
    leave();
    ret_far(4);
    return; /* retf 4 */
}
