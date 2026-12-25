/* Test-side implementations of the loader-path Host* functions declared in lifted/platform.h.
   develop/host/ is only a reference; it is not included. Each body follows the proof in the
   platform.h comment. Unproven parts are left as `unknown` in the comment. */

#define _CRT_SECURE_NO_WARNINGS
#include "runtime.h"
#include "calls.h"
#include "platform.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

/* WASAPI shared-mode output (U6): the PCM consumer device replacing main's
   waveOut queue (3bbf7c7/95a1e65 were not ported; see plan). */
#include <mmdeviceapi.h>
#include <audioclient.h>

/* Set by test_loader.cpp: directory holding the .32 modules, with a trailing separator. */
extern const char *g_module_dir;

uint16_t DosMemAllocSeg(uint32_t bytes);
uint16_t DosMemResizeSeg(uint16_t sel, uint32_t bytes);
static void DumpFramebufferBmp(const char *path);
void HostAudioDumpWav(const char *path);   /* defined below with the audio pump */

/* DX12 window presenter (present_dx12.cpp), on by default; ITSDEMO_PRESENT=0
   keeps it headless. */
int HostPresentEnabled();
void HostPresentOpen();
void HostPresentFrame();
void HostPresentFinish(int msec);
double HostPresentRefreshHz();   /* 0.0 when no window is open */

namespace {

/* IOResult status. Cleared by HostIOResult, set by a failed seek. */
uint16_t g_io_status = 0;

/* Handle table. The Pascal record keeps index + 1 in word 0; the DOS handle value is not modeled. */
FILE *g_files[16] = {};
char g_file_names[16][32] = {};  /* TEMP: which file each handle is */

uint16_t rd16(const uint8_t *p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
void wr16(uint8_t *p, uint16_t v) { p[0] = static_cast<uint8_t>(v); p[1] = static_cast<uint8_t>(v >> 8); }
uint32_t rd32(const uint8_t *p) { return rd16(p) | (static_cast<uint32_t>(rd16(p + 2)) << 16); }
void wr32(uint8_t *p, uint32_t v) { wr16(p, static_cast<uint16_t>(v)); wr16(p + 2, static_cast<uint16_t>(v >> 16)); }

std::string pascal_text(const unsigned char *s) {
    return std::string(reinterpret_cast<const char *>(s + 1), s[0]);
}

/* Base name, upper-cased: the game passes "H:\DIR\NAME" style paths, the extracted
   MegaFile entries are stored by bare upper-case name. */
std::string base_name(std::string s) {
    const size_t sep = s.find_last_of("\\/:");
    if (sep != std::string::npos)
        s = s.substr(sep + 1);
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] >= 'a' && s[i] <= 'z')
            s[i] = static_cast<char>(s[i] - 'a' + 'A');
    return s;
}

FILE *file_of(const uint8_t *rec) {
    const uint16_t h = rd16(rec);
    return (h == 0 || h > 16) ? nullptr : g_files[h - 1];
}

/* Absolute value of the longint at record offset +0x1C (the FileSize field). */
uint32_t abs_size(const uint8_t *rec) {
    const int32_t s = static_cast<int32_t>(rd32(rec + 0x1C));
    return static_cast<uint32_t>(s < 0 ? -s : s);
}

/* Host pointer for a far address with 32-bit offset. The data segment maps to g, as in host_ptr. */
uint8_t *far_ptr(uint16_t seg, uint32_t off) {
    return host_ptr32(seg, off);
}

}  // namespace

uint16_t HostLoad32BitCode(const unsigned char *name, uint8_t *out)
{
    const std::string path = std::string(g_module_dir) + base_name(pascal_text(name));
    FILE *f = std::fopen(path.c_str(), "rb");
    if (f == nullptr) {
        /* An IOResult after Reset returns 0x64 with nothing else done (platform.h). */
        return 0x64;
    }

    std::fseek(f, 0, SEEK_END);
    const long size = std::ftell(f);
    std::rewind(f);

    const uint16_t seg = DosMemAllocSeg(static_cast<uint32_t>(size));
    if (seg == 0) {
        std::fclose(f);
        return 1;
    }

    /* The block is addressed through sel_base[seg] (GetDOSMem.cpp), not seg:16. */
    uint8_t *img = host_ptr32(seg, 0);
    std::fread(img, 1, static_cast<size_t>(size), f);
    std::fclose(f);

    /* Every .32 module's entry code starts with `mov ds, word ptr cs:[<slot>]` (and
       `mov fs, word ptr cs:[<slot>]`), where <slot> is a header word the loader has to
       fill with the module's own selector (VRVECLIN +0xC4, WALL_320 +0x80/+0x82,
       VRFLR320 +0x78, VRSPR320 +0x24). Locate the slots by scanning for the idiom
       `2E 8E <modrm> <disp32>` (cs-override `mov Sreg, cs:[disp32]`, mod=00 rm=101).
       The idiom is in the code body, not the header: WALL_320's first occurrence is at
       +0x127E, so the scan has to cover the whole image. */
    int slotrep = 0;
    for (uint32_t i = 0; i + 7 < static_cast<uint32_t>(size); ++i) {
        if (img[i] == 0x2E && img[i + 1] == 0x8E && (img[i + 2] & 0xC7) == 0x05) {
            const uint32_t slot = rd32(img + i + 3);
            if (slot + 1 < static_cast<uint32_t>(size)) {
                wr16(img + slot, seg);
                (void)slotrep;
            }
        }
    }
    /* The lifted bodies are reached through the module registry (see
       develop/analysis/lift32.py and lifted/far32_targets.cpp). */
    std::string mod = base_name(pascal_text(name));
    const size_t dot = mod.find_last_of('.');
    if (dot != std::string::npos)
        mod.erase(dot);
    register_module32(seg, static_cast<uint32_t>(size), mod.c_str());

    /* The .32 module's parameters and statics live in the SAME block as its code: the
       slot the module loads into DS is the module's own selector (VRVECLIN +0xC4,
       VRFLR320 +0x78, VRSPR320 +0x24 all resolve to the image base; run 515-516,
       develop/analysis/findings.md "The .32 module DS/FS slots are code aliases").
       WALL_320 is the exception: its init overwrites cs:[0x80] with the G-area DSEG
       alias SetSeg(GetAdr(DSEG)+0x3AE0, limit 0x2E03), so its DS-relative statics are
       not in this image. */

    wr16(out + 0, 0);
    wr16(out + 2, 0);
    wr16(out + 4, seg);
    return 0;
}

/* Turbo Pascal Assign (55B0:0BAB, lifted/nosym_4e5ab.cpp) zero-fills the record to 0x30
   bytes and then writes the name there, so the name is a NUL-terminated C string at
   record + 0x30. The game's Reset (file 0x4315B, lifted/Reset.cpp) first matches that name
   against the MegaFile index that nosym_43e47.cpp loaded from ITSDEMO.EXE; on a match it
   re-Assigns the record to the archive name and rewrites +0x10/+0x12 and +0x1C/+0x1E.
   The index is proven (develop/megafile_manifest.txt): 78 entries, each entry's bytes live
   at [FileSize - stored_offset, +size). Every entry is extracted to the module directory,
   so opening the base name there is equivalent to the archive lookup. */
void HostReset(uint16_t rec_seg, uint16_t rec_off, uint16_t recsize)
{
    if (g_io_status != 0)
        return;

    uint8_t *file_record = host_ptr(rec_seg, rec_off);
    const char *raw = reinterpret_cast<const char *>(file_record + 0x30);
    std::string base(raw);
    const size_t sep = base.find_last_of("\\/:");
    if (sep != std::string::npos)
        base = base.substr(sep + 1);
    for (size_t i = 0; i < base.size(); ++i)
        if (base[i] >= 'a' && base[i] <= 'z')
            base[i] = static_cast<char>(base[i] - 'a' + 'A');

    std::string path = std::string(g_module_dir) + base;
    if (base == "ITSDEMO.EXE")
        path = "ITSDEMO.EXE"; /* the self-archiving program: nosym_43e47 opens the
                                 program itself and reads the MegaFile index trailer */
    FILE *f = std::fopen(path.c_str(), "rb");
    if (f == nullptr) {
        g_io_status = 2;  /* DOS "file not found" */
        return;
    }

    int slot = -1;
    for (int i = 0; i < 16; ++i)
        if (g_files[i] == nullptr) { slot = i; break; }
    if (slot < 0) {
        std::fclose(f);
        g_io_status = 4;  /* DOS "too many open files" */
        return;
    }
    g_files[slot] = f;
    std::fseek(f, 0, SEEK_END);
    const uint32_t size = static_cast<uint32_t>(std::ftell(f));
    std::rewind(f);

    wr16(file_record + 0x00, static_cast<uint16_t>(slot + 1));
    wr32(file_record + 0x10, 0);
    wr32(file_record + 0x1C, size);
    if (recsize == 2) {
        /* Text open path: +2=D7B1, BufSize +4=0x80, empty buffer, BufPtr at
           record+0x80, refill method 4984:180E at +0x14 and +0x18. */
        wr16(file_record + 0x02, 0xD7B1);
        wr16(file_record + 0x04, 0x80);
        wr16(file_record + 0x08, 0);
        wr16(file_record + 0x0A, 0);
        wr16(file_record + 0x0C, static_cast<uint16_t>(rec_off + 0x80));
        wr16(file_record + 0x0E, rec_seg);
        wr16(file_record + 0x14, 0x180E);
        wr16(file_record + 0x16, 0x4984);
        wr16(file_record + 0x18, 0x180E);
        wr16(file_record + 0x1A, 0x4984);
    }
}

uint32_t HostBlockRead(uint8_t *file_record, uint8_t *buf, uint32_t count)
{
    if (g_io_status != 0)
        return 0;
    FILE *f = file_of(file_record);
    if (f == nullptr)
        return 0;
    const size_t got = std::fread(buf, 1, count, f);
    wr32(file_record + 0x10, rd32(file_record + 0x10) + static_cast<uint32_t>(got));
    return static_cast<uint32_t>(got);
}

void HostReadLn(uint8_t *file_record, uint8_t *str, uint16_t maxlen)
{
    if (g_io_status != 0)
        return;
    FILE *f = file_of(file_record);
    if (f == nullptr)
        return;

    /* TP reads the whole line; characters past the string capacity are dropped
       but the line is still consumed, so a later ReadLn sees the next line. */
    uint8_t line[256];
    const unsigned cap = (maxlen > 255u) ? 255u : maxlen;
    unsigned len = 0;
    uint32_t consumed = 0;
    int c = EOF;
    while ((c = std::fgetc(f)) != EOF) {
        ++consumed;
        if (c == '\n')
            break;
        if (c == '\r') {
            const int n = std::fgetc(f);
            if (n == EOF)
                break;
            if (n == '\n')
                ++consumed;
            else
                std::ungetc(n, f);
            break;
        }
        if (len < cap)
            line[len++] = static_cast<uint8_t>(c);
    }

    wr32(file_record + 0x10, rd32(file_record + 0x10) + consumed);
    str[0] = static_cast<unsigned char>(len);
    for (unsigned i = 0; i < len; ++i)
        str[i + 1] = line[i];
}

int HostEof(uint8_t *file_record)
{
    FILE *f = file_of(file_record);
    if (f == nullptr)
        return 1;
    const long pos = std::ftell(f);
    return pos >= 0 && static_cast<uint32_t>(pos) >= abs_size(file_record);
}

void HostClose(uint8_t *file_record)
{
    if (g_io_status != 0)
        return;
    const uint16_t h = rd16(file_record);
    if (h == 0 || h > 16 || g_files[h - 1] == nullptr)
        return;
    std::fclose(g_files[h - 1]);
    g_files[h - 1] = nullptr;
    wr16(file_record, 0);
}

uint32_t HostFileSize(uint8_t *file_record)
{
    return abs_size(file_record);
}

uint32_t HostFilePos(uint8_t *file_record)
{
    return rd32(file_record + 0x10);
}

void HostRelSeek(uint8_t *file_record, uint32_t offset)
{
    if (g_io_status != 0)
        return;
    FILE *f = file_of(file_record);
    if (f == nullptr)
        return;

    const int64_t cur = static_cast<int32_t>(rd32(file_record + 0x10));
    const int64_t size = static_cast<int64_t>(abs_size(file_record));
    int64_t target = cur + static_cast<int32_t>(offset);
    if (target < 0)
        target = 0;
    if (target > size)
        target = size;

    const int64_t delta = target - cur;
    if (delta == 0)
        return;

    if (std::fseek(f, static_cast<long>(delta), SEEK_CUR) != 0) {
        /* unknown: the DOS error code is not mapped from errno; the errno value is kept. */
        g_io_status = static_cast<uint16_t>(errno);
        return;
    }
    wr32(file_record + 0x10, static_cast<uint32_t>(target));
}

void HostSeek(uint8_t *file_record, uint32_t position)
{
    int64_t p = static_cast<int32_t>(position);
    const int64_t size = static_cast<int64_t>(abs_size(file_record));
    if (p < 0)
        p = 0;
    if (p > size)
        p = size;
    const int64_t cur = static_cast<int32_t>(rd32(file_record + 0x10));
    HostRelSeek(file_record, static_cast<uint32_t>(p - cur));
}

uint16_t HostIOResult(void)
{
    const uint16_t s = g_io_status;
    g_io_status = 0;
    return s;
}

int HostFileExist(const unsigned char *name)
{
    if (g_io_status != 0)
        return 0;
    g_io_status = 0;
    const std::string raw = pascal_text(name);
    const std::string path = std::string(g_module_dir) + base_name(raw);
    FILE *f = std::fopen(path.c_str(), "rb");
    if (f == nullptr)
        return 0;
    std::fclose(f);
    return 1;
}

/* Playback-length regression metric: the retrace-seam count and the wall time
   from the first seam to Halt. The guest clock is the PIT (see HostServiceTimers
   and the CLOCK line below), so the demo's designed length shows up in wall time:
   the D1 loop breaks at MoverFrames=0x34D0 with MovieBreakTime=0x34C8 = 13512
   ticks of the divisor-0x2000 (145.6 Hz) retrace counter = 92.8 s. Run 7871
   measured 4425 seams / 127.5 s total with the mover running 34.7 s -> 127.5 s,
   and the reference recording (tmp/SOUND/youtube_Freq36000_InterpolationON.wav)
   has the 3D scene last 92 s and the whole demo 136 s. ITSDEMO_VCLK=1 ties the
   clock to the seam count instead and stretches this ~2x on a host that renders
   below 70 fps. */
static unsigned long g_seam_count = 0;
static LARGE_INTEGER g_wall_t0 {};

static void HostClockStatReport(void); /* defined with the timer state below */
static void ProfReport(void);          /* TEMP (perf): defined with the sampler below */
static void AudioFeedStop(void);       /* joins the WASAPI feed thread */

void HostHalt(unsigned code)
{
    AudioFeedStop();   /* stop feeding before the WAV tee is written */
    if (std::getenv("ITSDEMO_WAV"))
        HostAudioDumpWav("tmp\\audio_halt.wav");
    std::printf("HostHalt code=%u ax=%04X\n", code, static_cast<unsigned>(l_ax));
    std::fflush(stdout);
    HostPresentFinish(3000);  /* keep the window up so the ending is visible */
    std::exit(static_cast<int>(code));
}

void HostHaltMsg(const unsigned char *text)
{
    std::fwrite(text + 1, 1, text[0], stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

uint8_t HostResizeDOSMem(uint8_t *var_ptr, uint32_t size)
{
    if (rd32(var_ptr) == 0) {
        const uint16_t seg = DosMemAllocSeg(size);
        if (seg == 0)
            return 0;
        wr16(var_ptr + 0, 0);
        wr16(var_ptr + 2, seg);
        return 1;
    }
    /* non-null var: the EXE compares GetSegLen(block) with the new size, then
       shrinks in place (helper 41b9a) or copies into a fresh block via Move32
       and frees the old one. DosMemResizeSeg mirrors both and keeps the
       selector, so the pointer stored in var stays valid either way. */
    const uint32_t ptr = rd32(var_ptr);
    const uint16_t sel = static_cast<uint16_t>(ptr >> 16);
    if (DosMemResizeSeg(sel, size) == 0)
        return 0;
    return 1;
}

/* Trace stubs (test only): symbols the entry run reaches but this harness does not implement. Each prints its name, then returns 0. */
/* IFF/PBM decoder (test host). The archive LBMs are stored uncompressed, so a
   plain FORM/PBM reader is enough to reproduce what the EXE's own parser does. */
static uint32_t be32v(const uint8_t *p)
{
    return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) | p[3];
}

static uint16_t be16v(const uint8_t *p)
{
    return static_cast<uint16_t>((p[0] << 8) | p[1]);
}

static int decode_iff(const uint8_t *data, size_t size, PlatformImage *image)
{
    image->width = 0;
    image->height = 0;
    image->pixels = nullptr;
    image->handle = nullptr;

    if (size < 12 || std::memcmp(data, "FORM", 4) != 0 || std::memcmp(data + 8, "PBM ", 4) != 0)
        return 0;

    size_t form_end = 8 + be32v(data + 4);
    if (form_end > size)
        form_end = size;

    uint16_t w = 0, h = 0;
    uint8_t bpp = 8, compression = 0;
    const uint8_t *body = nullptr;
    size_t body_n = 0;

    for (size_t p = 12; p + 8 <= form_end; ) {
        const uint32_t csz = be32v(data + p + 4);
        if (std::memcmp(data + p, "BMHD", 4) == 0 && csz >= 8) {
            w = be16v(data + p + 8);
            h = be16v(data + p + 10);
            /* BMHD: width, height, xOff, yOff, nPlanes, masking, compression, pad,
               transparentColor, xAspect, yAspect, lLeft, lTop, lRight, lBottom. */
            bpp = data[p + 16];
            compression = data[p + 18];
        } else if (std::memcmp(data + p, "BODY", 4) == 0) {
            const size_t start = p + 8;
            body = data + start;
            body_n = csz;
            if (start + body_n > form_end)
                body_n = form_end - start;
        }
        p += 8 + ((csz + 1) & ~static_cast<uint32_t>(1));
    }

    if (w == 0 || h == 0 || body == nullptr || (bpp != 1 && bpp != 2 && bpp != 4 && bpp != 8))
        return 0;

    uint8_t *pixels = new uint8_t[static_cast<size_t>(w) * h];
    const size_t row_bits = static_cast<size_t>(w) * bpp;
    const size_t row_bytes = (row_bits + 7) / 8;
    size_t src = 0;

    for (size_t row = 0; row < h; ++row) {
        uint8_t *raw = new uint8_t[row_bytes];
        if (compression == 0) {
            if (src + row_bytes > body_n) { delete[] raw; delete[] pixels; return 0; }
            std::memcpy(raw, body + src, row_bytes);
            src += row_bytes;
        } else {
            std::memset(raw, 0, row_bytes);
            size_t out = 0;
            while (out < row_bytes && src < body_n) {
                const int8_t n = static_cast<int8_t>(body[src++]);
                if (n >= 0) {
                    const size_t cnt = static_cast<size_t>(n) + 1;
                    if (src + cnt > body_n) break;
                    for (size_t i = 0; i < cnt && out < row_bytes; ++i)
                        raw[out++] = body[src + i];
                    src += cnt;
                } else if (n != -128) {
                    if (src >= body_n) break;
                    const uint8_t v = body[src++];
                    for (size_t i = 0; i < static_cast<size_t>(1 - n) && out < row_bytes; ++i)
                        raw[out++] = v;
                }
            }
        }

        for (size_t x = 0; x < w; ++x) {
            const size_t bit = x * bpp;
            const size_t byte = bit / 8;
            const uint8_t shift = static_cast<uint8_t>(8 - bpp - (bit % 8));
            pixels[row * w + x] = static_cast<uint8_t>((raw[byte] >> shift) & (bpp == 8 ? 0xFF : (1u << bpp) - 1u));
        }
        delete[] raw;
    }

    image->width = w;
    image->height = h;
    image->pixels = pixels;
    image->handle = pixels;
    return 1;
}
/* LoadIFF256 (PMUtil, file 0x46F61): the EXE opens the file itself with
   Assign/Reset/Seek/SeekIFFBlock/BlockRead, then runs a ByteRun1 decoder that
   writes width bytes per row at dest_seg:0 with row pitch stride (lifted/platform.h).
   The archive LBMs are all uncompressed or ByteRun1, so reading the extracted
   entry here is equivalent to the game's own chunk walk. */
int HostLoadIFF256(uint16_t name_seg, uint16_t name_off, uint16_t width,
                   uint16_t height, uint16_t dest_seg, uint16_t stride)
{
    const uint8_t *np = host_ptr(name_seg, name_off);
    const std::string name = pascal_text(np);
    const std::string base = base_name(name);
    const std::string path = std::string(g_module_dir) + base;
    FILE *f = std::fopen(path.c_str(), "rb");
    if (f == nullptr) {
        g_io_status = 2;
        return 2;
    }
    std::fseek(f, 0, SEEK_END);
    const size_t size = static_cast<size_t>(std::ftell(f));
    std::rewind(f);
    std::vector<uint8_t> buf(size);
    const size_t got = std::fread(buf.data(), 1, size, f);
    std::fclose(f);

    PlatformImage image{};
    if (got != size || !decode_iff(buf.data(), size, &image)) {
        HostFreeIFF(&image);
        g_io_status = 0x64;
        return 0x64;
    }

    if (width > image.width)
        width = image.width;
    if (height > image.height)
        height = image.height;
    uint8_t *dest = host_ptr(dest_seg, 0);
    for (uint16_t row = 0; row < height; ++row)
        std::memcpy(dest + static_cast<size_t>(row) * stride,
                    image.pixels + static_cast<size_t>(row) * image.width, width);
    HostFreeIFF(&image);
    /* The real body sets DS:1B76:1B78 (the BODY stream byte counter, image
       0x470A9/0x470AF) once BODY streaming starts, and never clears it.
       SeekIFFBlock (image 0x43855) refuses to walk chunks while that pair is
       zero, so LoadPal (nosym_472c1, symbol LoadPal) needs it set by the first
       LoadIFF256. */
    mem16(kDataSeg, 0x1b76) = 1;
    mem16(kDataSeg, 0x1b78) = 0;
    g_io_status = 0;
    return 0;
}
/* PMUtil Readkey (file 0x426CF, retf): waits while g.KBP1 == g.KBP2, then
   Scankey() pops the word at KBBuff[KBP2*2] (DS:A3C0) and advances KBP2 with a
   0x1F mask, and Convkey turns the scan word into the character returned in AL.
   The host has no blocking input source, so when the ring is empty it returns 0
   instead of waiting. When a key is queued, pop it exactly like Scankey and
   return the character byte (the low byte of the scan word; Convkey's table is
   not modelled, so the ASCII conversion is approximate). */
unsigned char HostReadkey(void)
{
    if (g.KBP1 == g.KBP2)
        return 0;
    const uint16_t tail = static_cast<uint16_t>(g.KBP2 & 0x1F);
    uint16_t key = 0;
    std::memcpy(&key, &g.KBBuff[tail * 2], 2);
    uint32_t t = 0;
    std::memcpy(&t, &g.KBBuffTime[tail * 4], 4);
    std::memcpy(&g.LastKeyTimeStamp[0], &t, 4);  /* LastKeyTimeStamp (DS:1B4A) */
    g.KBP2 = static_cast<uint16_t>((g.KBP2 + 1) & 0x1F);
    return static_cast<unsigned char>(key & 0xFF);
}
/* PM_VESA VESA_SetMode contract (platform.h): nonzero when the INT 10h AX=4F02
   call would have returned AX=0x004F. The host has no real display mode, so the
   set always succeeds; the game only branches on this result. The host does have
   to remember the geometry, because the game switches to 640x480 here without
   touching GraphMode, and every read of the video window follows that. */
unsigned char HostVESA_SetMode(unsigned short mode_bx)
{
    DisplaySetVesa(mode_bx);
    return 1;
}
/* PMUtil DOSMaxAvail (file 0x41FE7): the largest free DOS block as a longint
   (DX:AX). D1_ReadParameters (unpacked 0x6ED8) HaltMsgs unless this is at least
   0x0053EC60 (~88 MB), so the host reports its own available physical memory,
   matching the old develop/host/host_mem.cpp. */
unsigned int HostDOSMaxAvail(void)
{
    MEMORYSTATUSEX status = {};
    status.dwLength = sizeof(status);
    if (!GlobalMemoryStatusEx(&status))
        return 0;
    if (status.ullAvailPhys > 0xFFFFFFFFu)
        return 0xFFFFFFFFu;
    return static_cast<unsigned int>(status.ullAvailPhys);
}

unsigned int HostHexValue(unsigned char const *text)
{
    /* PMUtil HexValue (file 0x44BE9) parses through the digit table
       "0123456789ABCDEF" at cs:3498 (file 0x44BD8): an optional '-', then
       upcase(hex digit) looked up in the table; the first character that is
       not in the table ends the scan. acc = acc * 16 + (pos - 1), negated at
       the end when the leading '-' was seen. */
    const unsigned char len = text[0];
    int idx = 1;
    bool neg = false;
    if (len >= 1 && text[1] == '-') {
        neg = true;
        idx = 2;
    }
    uint32_t acc = 0;
    static const char table[] = "0123456789ABCDEF";
    for (; idx <= (int)len; ++idx) {
        unsigned char c = text[idx];
        if (c >= 'a' && c <= 'z')
            c = (unsigned char)(c - ('a' - 'A'));
        const char *p = (const char *)std::memchr(table, c, 16);
        if (p == nullptr)
            break;
        acc = acc * 16u + (uint32_t)(p - table);
    }
    if (neg)
        acc = (uint32_t)(0u - acc);
    return acc;
}
unsigned int HostSeekIFFBlock(const uint8_t *chunk_id, uint8_t *file_record)
{
    if (g_io_status != 0)
        return 0;

    const uint32_t gate0 = static_cast<uint32_t>(ds16(0x1b76)) | (static_cast<uint32_t>(ds16(0x1b78)) << 16);
    const uint32_t gate1 = static_cast<uint32_t>(ds16(0x1b78)) | (static_cast<uint32_t>(ds16(0x1b7a)) << 16);
    if (gate0 == 0 && gate1 == 0) {
        g_io_status = 0x64;
        return 0;
    }

    FILE *f = file_of(file_record);
    if (f == nullptr) {
        g_io_status = 0x64;
        return 0;
    }

    uint8_t head[8];
    for (;;) {
        if (std::fread(head, 1, 8, f) != 8) {
            g_io_status = 0x64;
            return 0;
        }
        wr32(file_record + 0x10, rd32(file_record + 0x10) + 8);

        const uint32_t csz = be32v(head + 4);
        const uint32_t even = (csz + 1) & ~static_cast<uint32_t>(1);
        if (std::memcmp(head, chunk_id, 4) == 0)
            return even;
        HostRelSeek(file_record, even);
        if (g_io_status != 0)
            return 0;
    }
}
unsigned short HostAddVMMFile(unsigned short,unsigned char const *,unsigned char *) { unsigned short r = {}; return r; }
/* PMUtil DetectJoystick: the host has no game port, so no joystick is present
   (returns 0). This matches the real machine when no joystick is attached; the
   movement driver then reads only the keyboard. */
unsigned short HostDetectJoystick(void) { return 0; }
/* --- PMUtil timer (AddTimerProc) -----------------------------------------
   AddTimerProc (file 0x42DBA, win32 variant) delegates to HostAddTimerProc:
   flags byte (nonzero = armed), 8253 divisor (1193182/divisor = callback
   rate), and the callback far pointer seg:off. The win32 host DLL mirrored
   the entry into the guest's own timer table (DS:A7B2, stride 0x12:
   +0 offset, +2 segment; count DS:1B8A) so RemoveTimerProc (file 0x42E95,
   lifted) finds and removes it; mirror the same way here. ServiceTimers
   walks the guest table and far-calls each entry at its registered rate
   (divisor kept in the host slot), modeling the IRQ0-driven dispatch at
   guest re-entry points (SetPage/SetPal256/WaitVBL) and from D1_Time, the
   seam for the logo's pure spin-waits. Registrations so far: StartVertInt's
   vertical tick (4984:41B0 = nosym_458f0, divisor 0x2000, bumps DS:1B84 and
   the Tick dword DS:1B3A that SetPage/WaitVBL consume) and CharacterDemo1's
   D1_TickTock (0810:58C9, divisor 0x4590 -> ~67 Hz, bumps the
   D1_TickTockTime dword DS:29D6 that D1_Time returns while GameMusic==0). */
struct TimerSlot {
    uint16_t seg = 0, off = 0;
    uint32_t divisor = 0;
    unsigned char flags = 0;
    double accum = 0.0;
};
static TimerSlot g_timers[4];
static unsigned g_timer_fires[4] {}; /* callbacks run per slot (CLOCK line below) */
static double g_dt_total = 0.0;      /* time the divisor slots were advanced by */
static LARGE_INTEGER g_svc_t0 {};    /* QPC at the first service call */
static LARGE_INTEGER g_qpc_freq {}, g_qpc_last {};

/* ---- TEMP (perf): in-host sampling profiler ---------------------------------
   ITSDEMO_PROF=1 samples the main thread's RIP every ITSDEMO_PROFMS ms (default
   2) and prints a function histogram at HostHalt. ETW (xperf/wpr) needs admin,
   which this session does not have; suspending the main thread and reading its
   RIP needs none. The in-box dbghelp cannot read this toolchain's PDB
   (SymInitialize fails), so names come from the linker map (itsdemo_win.map), whose
   "Publics by Value" lines carry the full VA against the preferred base. */
#include <dbghelp.h>
#include <tlhelp32.h>
#include <algorithm>
#include <fstream>
#include <map>
#include <sstream>

static HANDLE g_prof_main;
static HANDLE g_prof_thread;
static volatile LONG g_prof_stop;
static CRITICAL_SECTION g_prof_lock;
static std::map<std::string, unsigned> g_prof_hist;
static unsigned g_prof_samples, g_prof_misses;
static DWORD64 g_prof_base;
static DWORD64 g_prof_size;
static DWORD g_prof_ms = 2;
static std::vector<std::pair<DWORD64, std::string>> g_prof_syms; /* rva, name */
struct ProfMod {
    DWORD64 base, size;
    std::string name;
};
static std::vector<ProfMod> g_prof_mods;

static void ProfLoadModules()
{
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE)
        return;
    MODULEENTRY32W me;
    me.dwSize = sizeof me;
    if (Module32FirstW(snap, &me)) {
        do {
            char a[MAX_PATH];
            WideCharToMultiByte(CP_UTF8, 0, me.szModule, -1, a, sizeof a, nullptr, nullptr);
            g_prof_mods.push_back({ reinterpret_cast<DWORD64>(me.modBaseAddr),
                                    me.modBaseSize, a });
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    std::sort(g_prof_mods.begin(), g_prof_mods.end(),
              [](const ProfMod &a, const ProfMod &b) { return a.base < b.base; });
}

static bool ProfLoadMap()
{
    char path[MAX_PATH];
    DWORD n = GetModuleFileNameA(nullptr, path, sizeof path);
    if (!n || n >= sizeof path)
        return false;
    std::string map = path;
    size_t dot = map.rfind(".exe");
    if (dot == std::string::npos)
        return false;
    map = map.substr(0, dot) + ".map";

    std::ifstream f(map);
    if (!f) {
        std::printf("PROF: cannot open %s\n", map.c_str());
        return false;
    }
    DWORD64 pref = 0;
    std::string line;
    while (std::getline(f, line)) {
        if (line.find("Preferred load address is") != std::string::npos) {
            std::istringstream is(line.substr(line.find("is") + 2));
            is >> std::hex >> pref;
            continue;
        }
        if (!pref)
            continue;
        std::istringstream is(line);
        std::string seg, name, va;
        if (!(is >> seg >> name >> va))
            continue;
        if (seg.size() != 13 || seg[4] != ':' || seg.compare(0, 5, "0001:") != 0)
            continue; /* only the code section */
        if (va.size() != 16)
            continue;
        DWORD64 v = 0;
        for (char c : va) {
            if (c >= '0' && c <= '9')
                v = v * 16 + (c - '0');
            else if (c >= 'a' && c <= 'f')
                v = v * 16 + (c - 'a' + 10);
            else if (c >= 'A' && c <= 'F')
                v = v * 16 + (c - 'A' + 10);
            else {
                v = 0;
                break;
            }
        }
        if (!v || v <= pref)
            continue;
        char und[512];
        /* UNDNAME_NO_ARGUMENTS must not be combined with NAME_ONLY: undname then
           returns the name shifted two bytes (host_ptr32 -> "st_ptr32"). */
        if (UnDecorateSymbolName(name.c_str(), und, sizeof und, UNDNAME_NAME_ONLY))
            name = und;
        else if (!name.empty() && name[0] == '?')
            name = name.substr(1, name.find("@@") - 1);
        g_prof_syms.push_back({ v - pref, name });
    }
    std::sort(g_prof_syms.begin(), g_prof_syms.end());
    return !g_prof_syms.empty();
}

static std::string ProfLookup(DWORD64 addr)
{
    if (addr < g_prof_base || addr >= g_prof_base + g_prof_size) {
        /* Attribute the sample to the loaded module that owns it (ntdll, ucrtbase,
           mmsys...): without that the wait and audio paths are invisible. */
        for (const ProfMod &m : g_prof_mods) {
            if (addr >= m.base && addr < m.base + m.size) {
                char tmp[80];
                /* Bucket the offset so a tight wait loop counts as one entry. */
                std::snprintf(tmp, sizeof tmp, "%s+0x%llX", m.name.c_str(),
                              static_cast<unsigned long long>((addr - m.base) & ~0x1FULL));
                return tmp;
            }
        }
        char tmp[48];
        std::snprintf(tmp, sizeof tmp, "unloaded+0x%llX",
                      static_cast<unsigned long long>(addr - g_prof_base));
        return tmp;
    }
    const DWORD64 rva = addr - g_prof_base;
    auto it = std::upper_bound(g_prof_syms.begin(), g_prof_syms.end(),
                               std::make_pair(rva, std::string()),
                               [](const std::pair<DWORD64, std::string> &a,
                                  const std::pair<DWORD64, std::string> &b) {
                                   return a.first < b.first;
                               });
    if (it == g_prof_syms.begin()) {
        char tmp[48];
        std::snprintf(tmp, sizeof tmp, "img+0x%llX", static_cast<unsigned long long>(rva));
        return tmp;
    }
    --it;
    return it->second;
}

static void ProfSampleOnce()
{
    if (SuspendThread(g_prof_main) == static_cast<DWORD>(-1))
        return;
    CONTEXT ctx;
    ctx.ContextFlags = CONTEXT_CONTROL;
    DWORD64 addr = 0;
    if (GetThreadContext(g_prof_main, &ctx))
        addr = ctx.Rip;
    ResumeThread(g_prof_main);
    if (!addr) {
        ++g_prof_misses;
        return;
    }
    const std::string name = ProfLookup(addr);
    EnterCriticalSection(&g_prof_lock);
    ++g_prof_hist[name];
    ++g_prof_samples;
    LeaveCriticalSection(&g_prof_lock);
}

static DWORD WINAPI ProfThread(LPVOID)
{
    for (;;) {
        Sleep(g_prof_ms);
        if (g_prof_stop)
            break;
        ProfSampleOnce();
    }
    return 0;
}

static void ProfStartIfNeeded()
{
    static bool started;
    if (started || !std::getenv("ITSDEMO_PROF"))
        return;
    started = true;
    if (const char *m = std::getenv("ITSDEMO_PROFMS"))
        g_prof_ms = static_cast<DWORD>(std::strtoul(m, nullptr, 0));
    if (g_prof_ms < 1)
        g_prof_ms = 1;
    InitializeCriticalSection(&g_prof_lock);
    g_prof_base = reinterpret_cast<DWORD64>(GetModuleHandle(nullptr));
    {
        auto *dos = reinterpret_cast<IMAGE_DOS_HEADER *>(static_cast<uintptr_t>(g_prof_base));
        auto *nt = reinterpret_cast<IMAGE_NT_HEADERS *>(
            static_cast<DWORD64>(g_prof_base) + dos->e_lfanew);
        g_prof_size = nt->OptionalHeader.SizeOfImage;
    }
    if (!ProfLoadMap()) {
        std::printf("PROF: symbol map load failed\n");
        return;
    }
    ProfLoadModules();
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(),
                         &g_prof_main, 0, FALSE, DUPLICATE_SAME_ACCESS))
        return;
    g_prof_thread = CreateThread(nullptr, 0, ProfThread, nullptr, 0, nullptr);
    std::printf("PROF: sampling every %lu ms, %zu map symbols\n", g_prof_ms,
                g_prof_syms.size());
}

static void ProfReport()
{
    if (!g_prof_thread)
        return;
    g_prof_stop = 1;
    WaitForSingleObject(g_prof_thread, 3000);
    const unsigned total = g_prof_samples ? g_prof_samples : 1;
    std::printf("PROF samples=%u misses=%u\n", g_prof_samples, g_prof_misses);
    std::vector<std::pair<unsigned, std::string>> v;
    for (const auto &kv : g_prof_hist)
        v.push_back({ kv.second, kv.first });
    std::sort(v.begin(), v.end(), [](const std::pair<unsigned, std::string> &a,
                                     const std::pair<unsigned, std::string> &b) {
        return a.first > b.first;
    });
    unsigned shown = 0;
    for (const auto &e : v) {
        if (shown++ >= 40)
            break;
        std::printf("PROF %6.2f%% %8u  %s\n", 100.0 * e.first / total, e.first,
                    e.second.c_str());
    }
    std::fflush(stdout);
}

/* TEMP: one-line snapshot of the timer table, called from HostSetPage so the
   state is visible once per frame instead of once per service call. */
static void PrintTimerState(unsigned frame)
{
    (void)frame;
}

static void CallGuestFar(uint16_t seg, uint16_t off)
{
    FarFn fn = lookup_far_target(seg, off);
    if (fn == nullptr)
        return;
    push(seg);
    push(0); /* fake return frame; the target's ret_far pops it */
    fn();
}

/* Deterministic virtual clock (default ON; ITSDEMO_VCLK=0 restores the wall
   clock): wall-clock dt makes the mover clock fire a different number of times
   per frame on every run, so the whole trajectory (camera angle, RotateRoom
   call index of any anomaly) drifts run-to-run and the same scene-frame number
   shows a different picture. In vclk mode the clock advances by a fixed step
   per HostServiceTimers call (the guest services timers from SetPage, WaitVBL
   and every SetPal256, so the call count is a deterministic function of guest
   code) plus one VBL per retrace seam. ITSDEMO_VCLK_DT overrides the step;
   default ~6.9us = one 145Hz mover tick per ~1000 service calls, close to the
   observed wall-clock fire rate. */
static double g_vclk_step = -1.0;
/* Per-retrace clock advance (VCLK): the frame boundary. The per-service-call
   step alone ties clock rate to the service-call count, which is ~2000/frame in
   the logo but only ~18/frame in the demo, so the 145Hz mover tick crawls. The
   retrace seam (SetPage/WaitVBL) is the deterministic frame boundary; add one
   VBL (1/70s, the 320x200 scene-mode panel rate; the EXE itself encodes no
   rate - findings.md "Clock provenance") there so the mover advances ~2/frame. */
static double g_vclk_pending = 0.0;
/* Guest-clock model. The EXE's clock is the kernel PIT (findings.md "Clock
   provenance"): StartVertInt (file 0x45912) registers a divisor-0x2000
   (6.866 ms, 145.6 Hz) callback that increments the retrace counter DS:1B84
   (nosym_458f0), and PMUtil WaitVBL (file 0x4596A) consumes that counter into
   g.Frames (DS:1B3E) - so g.Frames is the number of PIT ticks since the last
   frame, and the movers (CSF_Run/HDF_Run/PF_Run/PB_Run/PLF_Run/VRWD_LightManager/
   VRC_MoveCamera) multiply their step by it. The demo is therefore time-based:
   a slow machine gets a larger g.Frames and the same real-time motion, while the
   DMA audio (sample-clocked) keeps its fixed length.
   Default (ITSDEMO_VCLK unset or 0) = dt is the real elapsed wall time, which is
   what the PIT does. ITSDEMO_VCLK=1 = the deterministic model: a fixed step per
   service call plus 1/70 s per retrace seam, which pins the trajectory to the
   seam count so picture dumps repeat run to run; it makes guest time run at
   (seams/s)/70 of real time, so on a host that renders below 70 fps the video
   stretches while the audio does not (run 7856: 8005 seams in 236.7 s = 0.48x).
   Use 1 only for picture-verification runs. */
static bool VclkMode(void)
{
    static int v = -1;
    if (v < 0) {
        const char *e = std::getenv("ITSDEMO_VCLK");
        v = (e && std::atoi(e) != 0) ? 1 : 0;
    }
    return v == 1;
}

/* ---- PCM output (WASAPI shared mode) --------------------------------------
   The mixer (nosym_412a6) writes mono unsigned bytes into the 0x2000-byte PCM
   ring whose segment is DS:0xAB8C (snd_masm.md "PCM output 0x2000"); the
   8237/DSP model in runtime.cpp consumes it at the DSP time-constant rate.
   U6 replaces main's waveOut queue (3bbf7c7/95a1e65, not ported) with a
   WASAPI shared-mode consumer: every HostServiceTimers call copies the guest
   ring into a host ring (main 95a1e65's decoupling logic), converts 8-bit
   unsigned mono @ isa_dma_rate() to the device mix format (float32/int16,
   linear interpolation at the fractional page read position), and writes the
   render buffer. The device plays
   in wall time, so HostDevicePosition (frames played) is the DMA consumption
   clock and the mixer is throttled at the real device rate; with no device
   runtime.cpp falls back to the g_host_vclk integration (main 3bbf7c7).
   ITSDEMO_AUDIO=0 disables the device entirely. */
static std::vector<uint8_t> g_audio_tee;   /* WAV tee for offline check (ITSDEMO_WAV) */
static double g_audio_tee_rate = 0.0;

void HostAudioDumpWav(const char *path)
{
    if (g_audio_tee.empty())
        return;
    FILE *f = std::fopen(path, "wb");
    if (f == nullptr)
        return;
    const uint32_t rate = static_cast<uint32_t>(g_audio_tee_rate != 0.0 ? g_audio_tee_rate : 32258.0);
    const uint32_t data = static_cast<uint32_t>(g_audio_tee.size());
    unsigned char h[44] = {};
    std::memcpy(h, "RIFF", 4);
    h[4] = (uint8_t)((36 + data)); h[5] = (uint8_t)((36 + data) >> 8);
    h[6] = (uint8_t)((36 + data) >> 16); h[7] = (uint8_t)((36 + data) >> 24);
    std::memcpy(h + 8, "WAVEfmt ", 8);
    h[16] = 16; h[17] = 0; h[18] = 0; h[19] = 0;
    h[20] = 1; h[21] = 0;                       /* PCM */
    h[22] = 1; h[23] = 0;                       /* mono */
    h[24] = (uint8_t)rate; h[25] = (uint8_t)(rate >> 8);
    h[26] = (uint8_t)(rate >> 16); h[27] = (uint8_t)(rate >> 24);
    h[28] = (uint8_t)rate; h[29] = (uint8_t)(rate >> 8);
    h[30] = (uint8_t)rate; h[31] = (uint8_t)(rate >> 16); h[32] = (uint8_t)(rate >> 24);
    h[32] = 1; h[33] = 0;
    h[34] = 8; h[35] = 0;
    std::memcpy(h + 36, "data", 4);
    h[40] = (uint8_t)data; h[41] = (uint8_t)(data >> 8);
    h[42] = (uint8_t)(data >> 16); h[43] = (uint8_t)(data >> 24);
    std::fwrite(h, 1, 44, f);
    std::fwrite(g_audio_tee.data(), 1, g_audio_tee.size(), f);
    std::fclose(f);
}

/* The PCM feed runs on its own thread (see HostAudioPump): the guest thread
   stalls for whole render frames (max 749 ms between pumps in run 7899), and
   a feed gap longer than the endpoint queue makes the device underrun. */
static HANDLE g_feed_thread = nullptr;
static volatile LONG g_feed_stop = 0;
static void AudioFeedOnce(void);
static void AudioFeedThread(void);
static void AudioFeedStop(void);

namespace {

constexpr uint32_t kAudioRingBytes = 65536;  /* 2 s at 32 kHz, power of two */

struct WasapiOut {
    IAudioClient *client = nullptr;
    IAudioRenderClient *render = nullptr;
    WAVEFORMATEX *fmt = nullptr;      /* GetMixFormat; kept for process life */
    uint32_t buf_frames = 0;
    LARGE_INTEGER qpc_last {};        /* wall time at the last transfer-clock read */
    double gconsumed = 0.0;           /* transfer position in guest samples */
    SRWLOCK pos_lock = SRWLOCK_INIT;  /* the feed thread and the guest thread both read the clock */
    bool is_float = false;
    bool started = false;
    bool failed = false;
};
WasapiOut g_wasapi;

bool WasapiInit(void)
{
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
        std::printf("audio: CoInitializeEx failed\n");
        g_wasapi.failed = true;
        return false;
    }
    IMMDeviceEnumerator *en = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  __uuidof(IMMDeviceEnumerator), reinterpret_cast<void **>(&en));
    if (FAILED(hr) || en == nullptr) {
        std::printf("audio: no MMDeviceEnumerator hr=%08lX\n", static_cast<unsigned long>(hr));
        g_wasapi.failed = true;
        return false;
    }
    IMMDevice *dev = nullptr;
    hr = en->GetDefaultAudioEndpoint(eRender, eConsole, &dev);
    en->Release();
    if (FAILED(hr) || dev == nullptr) {
        std::printf("audio: no default render endpoint hr=%08lX\n", static_cast<unsigned long>(hr));
        g_wasapi.failed = true;
        return false;
    }
    hr = dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                       reinterpret_cast<void **>(&g_wasapi.client));
    dev->Release();
    if (FAILED(hr) || g_wasapi.client == nullptr) {
        std::printf("audio: IAudioClient activate failed hr=%08lX\n", static_cast<unsigned long>(hr));
        g_wasapi.failed = true;
        return false;
    }
    hr = g_wasapi.client->GetMixFormat(&g_wasapi.fmt);
    if (FAILED(hr) || g_wasapi.fmt == nullptr) {
        std::printf("audio: GetMixFormat failed hr=%08lX\n", static_cast<unsigned long>(hr));
        g_wasapi.failed = true;
        return false;
    }
    /* the mix format is float32 on every current endpoint; accept int16 too */
    const uint32_t sub = g_wasapi.fmt->wFormatTag == WAVE_FORMAT_EXTENSIBLE
        ? reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(g_wasapi.fmt)->SubFormat.Data1
        : g_wasapi.fmt->wFormatTag;
    g_wasapi.is_float = sub == 3 && g_wasapi.fmt->wBitsPerSample == 32;   /* KSDATAFORMAT_SUBTYPE_IEEE_FLOAT */
    const bool is16 = sub == 1 && g_wasapi.fmt->wBitsPerSample == 16;     /* KSDATAFORMAT_SUBTYPE_PCM */
    if (!g_wasapi.is_float && !is16) {
        std::printf("audio: unsupported mix format tag=%04X bits=%u\n",
                    static_cast<unsigned>(g_wasapi.fmt->wFormatTag),
                    static_cast<unsigned>(g_wasapi.fmt->wBitsPerSample));
        g_wasapi.failed = true;
        return false;
    }
    /* Shared buffer-only mode. The queue must stay SHORTER than the mixer's
       page lead: the EXE keeps its page write cursor [obj+0x30] = 0x71A =
       1818 samples = 40 ms ahead of the 8237 transfer cursor (proven in
       findings.md), and the host reads the page at the transfer position.
       With a 50 ms queue the host had to read 50 ms ahead of the device,
       i.e. past the write cursor: run 7899 measured the reader ahead of the
       writer 96 % of the time (READAHEAD -3909..+3829), which re-reads
       last-lap bytes = the crackle. 20 ms leaves the mixer 20 ms of margin.
       The feed thread (5 ms cadence) is what makes a short queue safe; the
       guest thread cannot feed at all during a render frame. */
    hr = g_wasapi.client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 200000, 0, g_wasapi.fmt, nullptr);
    if (FAILED(hr))
        hr = g_wasapi.client->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 0, 0, g_wasapi.fmt, nullptr);
    if (FAILED(hr)) {
        std::printf("audio: Initialize failed hr=%08lX\n", static_cast<unsigned long>(hr));
        g_wasapi.failed = true;
        return false;
    }
    g_wasapi.client->GetBufferSize(&g_wasapi.buf_frames);
    hr = g_wasapi.client->GetService(__uuidof(IAudioRenderClient), reinterpret_cast<void **>(&g_wasapi.render));
    if (FAILED(hr) || g_wasapi.render == nullptr) {
        std::printf("audio: GetService render failed hr=%08lX\n", static_cast<unsigned long>(hr));
        g_wasapi.failed = true;
        return false;
    }
    hr = g_wasapi.client->Start();
    if (FAILED(hr)) {
        std::printf("audio: Start failed hr=%08lX\n", static_cast<unsigned long>(hr));
        g_wasapi.failed = true;
        return false;
    }
    g_wasapi.started = true;
    g_feed_stop = 0;
    g_feed_thread = CreateThread(nullptr, 0, [](LPVOID) -> DWORD {
        AudioFeedThread();
        return 0;
    }, nullptr, 0, nullptr);
    return true;
}

}  // namespace

/* The 8237/DSP transfer clock in guest-sample units.
   On real hardware the 8237 moves bytes from the DMA page into the DSP FIFO at
   the DSP sample clock (1e6/(256-time constant)), continuously and in real
   time: it is not throttled by how often the CPU services anything. So the
   transfer position is wall time scaled by isa_dma_rate(), frozen only while
   the DMA is stopped (dma1_stop/dma1_arm in runtime.cpp). Feeding it from the
   host's WASAPI write count instead (runs up to 7868) made the guest timeline
   follow the render loop: at 35 fps the pump cannot keep the 22 ms endpoint
   queue full, the device starves, and the music stretches to 0.70x (run 7865:
   gconsumed 45,454/s for the first 30 s, then ~32,000/s; tee 96 s for a 127 s
   run). Rate changes fold in incrementally. -1.0 when no device is active. */
double HostDevicePosition(void)
{
    if (!g_wasapi.started)
        return -1.0;
    /* The feed thread and the guest thread both advance this clock, so the
       dt accumulation is serialised. */
    SRWLOCK &lk = g_wasapi.pos_lock;
    AcquireSRWLockExclusive(&lk);
    LARGE_INTEGER now, freq;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    if (g_wasapi.qpc_last.QuadPart != 0) {
        const double dt = static_cast<double>(now.QuadPart - g_wasapi.qpc_last.QuadPart) /
                          static_cast<double>(freq.QuadPart);
        if (dt > 0.0)
            g_wasapi.gconsumed += dt * isa_dma_rate();
    }
    g_wasapi.qpc_last = now;
    const double pos = g_wasapi.gconsumed;
    ReleaseSRWLockExclusive(&lk);
    return pos;
}

/* One feed pass: drain the endpoint queue and copy guest PCM into it. Runs on
   the feed thread (5 ms cadence), never on the guest thread. */
static void AudioFeedOnce(void)
{
    const double rate = isa_dma_rate();
    const uint16_t pcm_seg = mem16(kDataSeg, 0xab8c);

    static double s_gpos = -1.0;    /* absolute guest sample position fed */
    if (pcm_seg == 0)
        return;

    /* The DMA page is one circular 8192-byte buffer that the mixer fills
       ahead of the transfer cursor: nosym_412a6 keeps its write cursor
       ([obj+0x34]) exactly the lead word ([obj+0x30] = 0x71A) past the cursor
       the 8237 count port reports, and the mixer pre-fills the page with 0x80
       (the Fill32D of 0x8000 at Mix start). A real DMA reads whatever that
       page holds, so the host reads it at the transfer cursor: no linear
       sample space, no inserted silence, and a DMA restart (the EXE restarts
       the transfer ~10 times a second) costs nothing. */
    const bool running = isa_dma_running();
    const double pos = isa_dma_consumed();
    if (s_gpos < 0.0 || pos - s_gpos > 8192.0 || s_gpos - pos > 8192.0)
        s_gpos = pos;               /* (re)lock onto the transfer clock */

    /* Fill the render buffer from the DMA page at the transfer cursor. */
    UINT32 padding = 0;
    if (FAILED(g_wasapi.client->GetCurrentPadding(&padding)))
        return;
    /* Write exactly what the transfer clock says elapsed since the last pass
       (and prefill the whole queue on the first pass). Writing "whatever the
       endpoint has free" instead makes the page read cursor free-run: it drifts
       to the queue depth ahead of the transfer cursor and laps the mixer's page
       write cursor, which the EXE keeps only 0x71A = 1818 bytes ahead of the
       cursor (READAHEAD negative in runs 7899/7900 = the crackle). Locked to
       the cursor, the full 1818-byte lead is margin. */
    const double mixrate = static_cast<double>(g_wasapi.fmt->nSamplesPerSec);
    UINT32 avail = g_wasapi.buf_frames - padding;
    if (avail == 0)
        return;
    /* How much to write: the wall feed clock, which keeps running while the DMA
       is stopped (the device still plays; the page holds silence). Writing only
       what the DMA-gated clock advances drains the queue during every silent
       stretch and the endpoint underruns (padzero=866 in run 7901). The guest
       samples actually fed (`written`) are charged back to the feed clock, so a
       pass that cannot write its whole backlog keeps the remainder instead of
       dropping it. */
    static double s_fpos = -1.0;
    const double fpos = HostDevicePosition();
    if (s_fpos < 0.0)
        s_fpos = fpos;
    double owed = fpos - s_fpos;
    if (owed < 0.0)
        owed = 0.0;
    if (owed > 4096.0)
        owed = 4096.0;              /* late feed: cap the backlog */
    static bool s_primed = false;
    UINT32 want = static_cast<UINT32>(owed * mixrate / rate + 0.5);
    if (!s_primed) {                /* prefill the whole queue once */
        want = avail;
        s_primed = true;
    }
    if (want > avail)
        want = avail;
    if (want == 0)
        return;
    const double written = static_cast<double>(want) * rate / mixrate;
    s_fpos += written;
    /* The page read cursor advances at the transfer rate (the same wall clock
       scaled by isa_dma_rate), so it cannot lap the mixer write cursor, which
       the EXE keeps [obj+0x30] = 0x71A = 1818 bytes ahead of it. It is NOT
       re-derived from `pos` every pass: that jitters the position by the
       pass-cadence noise and repeats or skips samples (light crackle, run 7902).
       The relock above catches a real drift (a DMA restart). */
    const double step = running ? written / static_cast<double>(want) : 0.0;
    UINT8 *data = nullptr;
    if (FAILED(g_wasapi.render->GetBuffer(want, &data)))
        return;
    const uint32_t ch = g_wasapi.fmt->nChannels;
    const bool tee_on = !g_audio_tee.empty() || std::getenv("ITSDEMO_WAV") != nullptr;
    static double s_tpos = -1.0;   /* tee: absolute guest sample index reached */
    if (tee_on && (s_tpos < 0.0 || s_tpos < s_gpos - 8192.0 || s_tpos > s_gpos + 8192.0))
        s_tpos = s_gpos;           /* (re)align the tee with the transfer cursor */
    for (UINT32 i = 0; i < want; ++i) {
        /* The device frame rate is the mix format's, not the DMA byte rate, so
           the page read position is fractional. Interpolate linearly: reading
           the nearest byte (45454 -> 48000 is a non-integer ratio) drops and
           duplicates samples at an irregular rate, which sounds like a
           swishing hiss over the music. */
        const uint32_t ip = static_cast<uint32_t>(s_gpos);
        const double fr = s_gpos - static_cast<double>(ip);
        const uint8_t v0 = running ? static_cast<uint8_t>(mem8(pcm_seg, static_cast<uint16_t>(ip & 0x1FFFu))) : 0x80u;
        const uint8_t v1 = running ? static_cast<uint8_t>(mem8(pcm_seg, static_cast<uint16_t>((ip + 1u) & 0x1FFFu))) : 0x80u;
        const double sv = static_cast<double>(v0) - 128.0 +
            (static_cast<double>(v1) - static_cast<double>(v0)) * fr;
        if (g_wasapi.is_float) {
            float *o = reinterpret_cast<float *>(data);
            const float f = static_cast<float>(sv * (1.0 / 128.0));
            for (uint32_t c = 0; c < ch; ++c)
                o[i * ch + c] = f;
        } else {
            int16_t *o = reinterpret_cast<int16_t *>(data);
            const int16_t q = static_cast<int16_t>(sv * 256.0);
            for (uint32_t c = 0; c < ch; ++c)
                o[i * ch + c] = q;
        }
        s_gpos += step;
        if (tee_on) {
            /* one byte per guest sample crossed (guest-rate timeline), not per
               device frame: the device frame rate is the mix format's. */
            g_audio_tee_rate = rate;
            while (s_tpos < s_gpos && g_audio_tee.size() < (8u << 20)) {
                const uint16_t tro = static_cast<uint16_t>(
                    static_cast<uint32_t>(s_tpos) & 0x1FFFu);
                const uint8_t tv = running ? static_cast<uint8_t>(mem8(pcm_seg, tro)) : 0x80u;
                g_audio_tee.push_back(tv);
                ++s_tpos;
            }
        }
    }
    g_wasapi.render->ReleaseBuffer(want, 0);
}

/* 5 ms cadence with a high-resolution waitable timer (same technique as
   HostRetraceWait): the queue is 20 ms, so a missed tick still leaves margin. */
static void AudioFeedThread(void)
{
    HANDLE tm = CreateWaitableTimerExW(nullptr, nullptr,
                                       CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (tm == nullptr)
        tm = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    if (tm == nullptr) {
        while (!g_feed_stop) {
            Sleep(5);
            AudioFeedOnce();
        }
        return;
    }
    for (;;) {
        LARGE_INTEGER due {};
        due.QuadPart = -5 * 10000LL;   /* relative 5 ms, 100 ns units */
        SetWaitableTimer(tm, &due, 0, nullptr, nullptr, FALSE);
        WaitForSingleObject(tm, INFINITE);
        if (g_feed_stop)
            break;
        AudioFeedOnce();
    }
    CloseHandle(tm);
}

static void AudioFeedStop(void)
{
    if (g_feed_thread == nullptr)
        return;
    InterlockedExchange(&g_feed_stop, 1);
    WaitForSingleObject(g_feed_thread, 4000);
    CloseHandle(g_feed_thread);
    g_feed_thread = nullptr;
}

/* The guest call site stays where it is; the pump only opens the device and
   starts the feed thread once. */
void HostAudioPump(void)
{
    static int s_audio = -1;
    if (s_audio < 0)
        s_audio = (std::getenv("ITSDEMO_AUDIO") && std::atoi(std::getenv("ITSDEMO_AUDIO")) == 0) ? 0 : 1;
    if (!s_audio)
        return;
    if (!g_wasapi.started && !g_wasapi.failed)
        WasapiInit();
}

void HostServiceTimers(void)
{
    if (g_qpc_freq.QuadPart == 0 || g_qpc_last.QuadPart == 0) {
        QueryPerformanceFrequency(&g_qpc_freq);
        QueryPerformanceCounter(&g_qpc_last);
        if (g_svc_t0.QuadPart == 0)
            g_svc_t0 = g_qpc_last;
        return;
    }
    double dt;
    if (VclkMode()) {
        if (g_vclk_step < 0.0) {
            const char *e = std::getenv("ITSDEMO_VCLK_DT");
            g_vclk_step = e && std::atof(e) > 0.0 ? std::atof(e) : 6.9e-6;
        }
        dt = g_vclk_step + g_vclk_pending;
        g_vclk_pending = 0.0;
    } else {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        dt = static_cast<double>(now.QuadPart - g_qpc_last.QuadPart) /
             static_cast<double>(g_qpc_freq.QuadPart);
        g_qpc_last = now;
    }
    g_dt_total += dt; /* CLOCK line below */
    if (dt < 0.0 || dt > 1.0)
        return;
    /* Drain the device first so the mixer pump dispatched below sees the
       freshest device position (the DMA consumption clock). */
    HostAudioPump();
    const uint16_t count = (g.w_1b8a < 0x10) ? g.w_1b8a : 0x10;
    /* EXE kernel dispatcher (file 0x42BBD): an entry whose flags word
       [entry+0xc]==0 is skipped ONLY while the kernel gate DS:A802==1
       (set by kernel proc file 0x42EFC, cleared-with-dispatch by 0x42F05;
       only the kernel touches A802, and it inits to 0). flags=0 entries
       therefore normally fire - the PMSound service 4528:3905 is one. */
    const uint16_t gate = mem16(kDataSeg, 0xa802);
    for (uint16_t i = 0; i < count; ++i) {
        const uint16_t off = mem16(kDataSeg, static_cast<uint16_t>(0xa7b2 + 0x12 * i));
        const uint16_t seg = mem16(kDataSeg, static_cast<uint16_t>(0xa7b2 + 0x12 * i + 2));
        const uint16_t eflags = mem16(kDataSeg, static_cast<uint16_t>(0xa7b2 + 0x12 * i + 0xc));
        TimerSlot *slot = nullptr;
        unsigned slot_idx = 0;
        for (TimerSlot &s : g_timers)
            if (s.off == off && s.seg == seg) { slot = &s; slot_idx = static_cast<unsigned>(&s - g_timers); break; }
        if (slot == nullptr || slot->divisor == 0)
            continue;
        if (gate == 1 && eflags == 0)
            continue;
        slot->accum += dt;
        const double period = static_cast<double>(slot->divisor) / 1193182.0;
        int spins = 0;
        while (slot->accum >= period && spins < 8) {
            slot->accum -= period;
            ++spins;
            ++g_timer_fires[slot_idx]; /* TEMP */
            CallGuestFar(seg, off);
        }
    }
    /* vclk: mover clock, and the DMA consumption fallback while no output
       device is active (U6: with a device, dma_consumed_total uses
       HostDevicePosition instead). */
    g_host_vclk += dt;
}

/* Guest-clock regression metric. dtsum is the time the divisor slots were
   advanced by and wall is the wall time the timer loop was alive; they must be
   equal, which is what proves the guest clock runs at the PIT rate rather than
   at the render rate. ticks is the divisor-0x2000 retrace counter (the callback
   that bumps DS:1B84, the source of g.Frames), which the EXE designed to run at
   1193182/8192 = 145.6 Hz: run 7871 measured 18572 ticks / 127.523 s. */
static void HostClockStatReport(void)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    unsigned ticks = 0;
    for (unsigned i = 0; i < 4; ++i)
        if (g_timers[i].off == 0x41B0 && g_timers[i].seg == 0x4984) /* StartVertInt */
            ticks += g_timer_fires[i];
    const double wall = g_svc_t0.QuadPart
        ? static_cast<double>(now.QuadPart - g_svc_t0.QuadPart) /
              static_cast<double>(g_qpc_freq.QuadPart)
        : 0.0;
    (void)ticks;
    (void)wall;
}

void HostAddTimerProc(unsigned char flags, unsigned int divisor, unsigned short seg, unsigned short off)
{
    if (divisor == 0)
        return;
    /* ゲストの DS:A7B2 登録表が正。RemoveTimerProc は表を詰めるだけでホスト側
       スロットは残すため、表を見ずにスロットだけで重複判定すると、削除後の
       再登録(StartVertInt など)が登録表へ追加されずタイマーが死んだままになる。 */
    const uint16_t count = (g.w_1b8a < 0x10) ? g.w_1b8a : 0x10;
    for (uint16_t i = 0; i < count; ++i) {
        if (mem16(kDataSeg, static_cast<uint16_t>(0xa7b2 + 0x12u * i)) != off ||
            mem16(kDataSeg, static_cast<uint16_t>(0xa7b2 + 0x12u * i + 2)) != seg)
            continue;
        for (TimerSlot &s : g_timers)
            if (s.off == off && s.seg == seg) { s.flags = flags; return; }
        return; /* 表には有るがホスト側スロットが無い: 実行できない */
    }
    int free_slot = -1;
    for (int i = 0; i < 4; ++i) {
        if (g_timers[i].off == 0 && g_timers[i].seg == 0) { free_slot = i; break; }
        if (g_timers[i].off == off && g_timers[i].seg == seg) { free_slot = i; break; }
    }
    if (free_slot < 0 || g.w_1b8a >= 4)
        return;
    TimerSlot &s = g_timers[free_slot];
    s.accum = 0.0;
    s.seg = seg; s.off = off; s.divisor = divisor; s.flags = flags;
    mem16(kDataSeg, static_cast<uint16_t>(0xa7b2 + 0x12u * g.w_1b8a)) = off;
    mem16(kDataSeg, static_cast<uint16_t>(0xa7b2 + 0x12u * g.w_1b8a + 2)) = seg;
    g.w_1b8a = static_cast<uint16_t>(g.w_1b8a + 1);
}
void HostClearVMM(void) {}
void HostFreeIFF(PlatformImage *image)
{
    if (image == nullptr)
        return;
    delete[] static_cast<uint8_t *>(image->handle);
    image->handle = nullptr;
    image->pixels = nullptr;
}
void HostFreeMusic(void) {}
void HostInitGraphMode(void) {}
/* PMUtil InitMouse (INT 33h AX=0Ch): registers the mouse event handler at code
   offset 0x1111 with the given event mask. That handler is a callback whose
   segment is not proven, so the host records nothing and runs nothing (no mouse
   input is fed). */
void HostInitMouse(unsigned short,unsigned short) {}
void HostRemoveTimerProc(unsigned short seg, unsigned short off)
{
    for (TimerSlot &s : g_timers)
        if (s.seg == seg && s.off == off) { s = TimerSlot {}; return; }
}
/* PM_VESA ScreenPresent ("DirectX framebuffer replacement"): flush the current
   framebuffer window to the display. The DX12 presenter samples far_arena+0x420000
   with the live CurrPal, so presenting is just pushing one frame when enabled.
   (The presenter is also driven from HostSetPage; this is the EXE's own flush.) */
void HostScreenPresent(void)
{
    if (HostPresentEnabled())
        HostPresentFrame();
}
/* The master-volume gate lives in the lifted SetMasterVol.cpp; nothing in src
   calls this stub. Kept for the host API surface declared in platform.h. */
void HostSetMasterVol(unsigned short vol) { (void)vol; }
/* --- DAC state -----------------------------------------------------------
   Palette bytes are 6-bit: FadePal (file 0x45A11) clamps a rising byte to
   0x3F, and SetPal256 (file 0x459F2) passes the DS:A486 CurrPal source
   unchanged. HostSetPal256 receives the native pointer of the source far
   ptr; store it as the DAC so framebuffer dumps/presents use it. */
static uint8_t g_dac[768];
static bool g_dac_logged;
static unsigned g_setpage_calls;
volatile unsigned g_setpage_watch;  /* TEMP: watchdog stall detector reads this */
void HostSetPal256(unsigned char const *rgb768){
    HostServiceTimers();
    if (rgb768 == nullptr)
        return;
    std::memcpy(g_dac, rgb768, sizeof(g_dac));
}
void HostSetPalette(unsigned char index,unsigned char r,unsigned char g_,unsigned char b)
{
    g_dac[index * 3 + 0] = r;
    g_dac[index * 3 + 1] = g_;
    g_dac[index * 3 + 2] = b;
}

/* --- framebuffer BMP dump -------------------------------------------------
   Video selector 0x0030 (GDT entry 6, DS:A946) maps to far_arena+0x420000
   (GoProtected). The geometry is the guest's GraphMode (see VideoMode()): the
   logo and menus run GraphMode 4 (VESA 0x101, 640x480, pitch 640) while the
   CharacterDemo1 3D engine runs GraphMode 3 (BIOS mode 13h, 320x200, pitch 320).
   The DAC the picture shows with is the guest CurrPal (DS:A486): FadePal
   (file 0x45A11) walks it toward a source and SetPal256 (file 0x459F2)
   refreshes it; D1_Menu's SetPal256 argument is zero-filled by nosym_4fa7e
   (rep stosb), so the HostSetPal256 stream alone stays black.
   Dump 8bpp BI_RGB bottom-up with CurrPal scaled 6-bit -> 8-bit. */
/* One BMP writer for the whole project: temp_dump_fb_geom (lifted/PageFlip.cpp) takes the
   geometry, so a dump can never be read at a width the guest never set. The old copy
   here wrote "14+40+1024" straight into a byte initializer for biOffBits, which
   truncated to 0x36 and made viewers read the palette as pixels. */
static void DumpFramebufferBmp(const char *path)
{
    (void)path;
}

/* The D1_Menu key-wait loop calls SetPage(0)+Keypressed() every iteration; the
   original Triton host fills the key ring (KBP1/KBBuff@A3C0) from its Win32
   keyboard hook, which this host never feeds. Inject keys to drive the menu.
   D1_Menu keeps a selection index bp_c18 = 0..4 (L_000056e4: Down scan 0xD0 and
   Tab 0x0F increment it mod 5; Up 0xC8 and 0x10F decrement it). Space 0x39 and
   Enter 0x1C (L_00005729) act on the index: 0 starts the demo with D1_Loop=0
   (one pass), 1 sets g.D1_Loop=1 (the demo restarts from the menu at the break),
   2 cycles the sampling-frequency setting, 3 toggles the interpolation flag,
   4 leaves the menu and takes the exit path (fade-out -> Int10(3) -> Halt(0)).
   The default index is 0, so one Enter starts a single (non-looping) demo. */
void HostInjectKey(uint16_t key)
{
    uint16_t p = static_cast<uint16_t>(g.KBP1 & 0x1F);
    std::memcpy(&g.KBBuff[p * 2], &key, 2);
    const uint32_t t = 0;
    std::memcpy(&g.KBBuffTime[p * 4], &t, 4);
    g.KBP1 = static_cast<uint16_t>((g.KBP1 + 1) & 0x1F);
}
/* Emulated CRTC retrace. SetPage (file 0x459A2) waits for vertical retrace
   before writing the display start address, and WaitVBL (file 0x4596A) waits
   for one retrace; the lifted bodies hand that wait to the host. With the
   wall-clock guest clock (the default) this wait caps the frame rate the way the
   real CRTC's retrace wait does; it does not change the run's wall length,
   because the mover advances at the real 145.6 Hz either way. Without it the
   frame loop runs flat out (~570 fps) and renders wasted frames. With
   ITSDEMO_VCLK=1 (the seam-count clock) the trajectory is fixed by the seam
   count, so ITSDEMO_RETRACE=0 gives the same trajectory faster. Pace the seam at
   the panel rate of the display mode the guest last set (g_display.refresh_hz:
   the 320x200 scene is 70 Hz, the VESA 0x101 logo/menu screens are 60 Hz;
   findings.md "Clock provenance"). When a window is open the seam takes the
   refresh the display reports only with ITSDEMO_SEAMREFRESH=1: the swap chain
   consumes at that rate, and a second wait on the panel grid in the presenter
   beats against this schedule (run 7911: 70 Hz seam + 60 Hz presenter = 40 fps,
   MOVIEBREAK Frames=4). Capping the seam at the panel rate instead of 70 Hz does
   remove that beat (run 7912: steady 60.0 fps), but it also changes where the
   run ends: the Director sequences advance per frame, so the 3D sequence reached
   command 22/57 at the halt instead of 41/57 (run 7912 vs 7903). The per-mode
   seam rate is the default now (0x101 -> 60 Hz); the panel cap stays opt-in
   because it also overrides the 70 Hz scene mode. */
static void HostRetraceWait(void)
{
    static double hz = -1.0;
    static bool hz_env = false;
    static bool seam_refresh = false;
    static LARGE_INTEGER next {};
    if (hz < 0.0) {
        const char *e = std::getenv("ITSDEMO_RETRACE");
        hz_env = e != nullptr;
        hz = e ? std::atof(e) : 70.0;
        seam_refresh = std::getenv("ITSDEMO_SEAMREFRESH") != nullptr;
        if (g_qpc_freq.QuadPart == 0)
            QueryPerformanceFrequency(&g_qpc_freq);
        QueryPerformanceCounter(&next);
    }
    ++g_seam_count;
    if (g_wall_t0.QuadPart == 0) {
        QueryPerformanceCounter(&g_wall_t0);
    }
    if (VclkMode()) { /* deterministic pacing: one VBL per retrace seam */
        g_vclk_pending += 1.0 / 70.0;
        /* The clock advance no longer depends on how long the seam really took,
           so the wall-clock wait below only controls playback speed: it is kept
           so the window shows the movie at its real rate, and ITSDEMO_RETRACE=0
           skips it for a fast run of the same trajectory. */
    }
    double rate = hz;
    if (!hz_env) {
        if (seam_refresh) {
            const double r = HostPresentRefreshHz();
            if (r > 0.0)
                rate = r;  /* one schedule: the seam is also the panel-rate cap */
        } else if (g_display.refresh_hz > 0.0) {
            rate = g_display.refresh_hz; /* the panel rate of the mode the guest set */
        }
    }
    if (rate <= 0.0 || g_qpc_freq.QuadPart == 0)
        return;
    const LONGLONG step = static_cast<LONGLONG>(g_qpc_freq.QuadPart / rate);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    /* A retrace wait waits for the NEXT boundary, not for a full period from
       now: a frame that overran its boundary only waits for the remainder of
       the current one (the guest polls 0x3DA, it does not lose a whole frame).
       The old resync-then-add-step made every late frame pay a fresh 14.3 ms,
       which halved the frame rate (run 7877: 4451 seams / 127.6 s = 35 fps).
       A gap longer than a second is a non-frame phase (logo, menu, load), so
       the schedule resyncs there as before. */
    if (now.QuadPart - next.QuadPart > g_qpc_freq.QuadPart)
        next.QuadPart = now.QuadPart;
    while (next.QuadPart < now.QuadPart)
        next.QuadPart += step; /* skip the boundaries this frame missed */
    const LONGLONG freq = g_qpc_freq.QuadPart;
    /* Sleep() has a 15.6 ms period here (no timeBeginPeriod), which overshoots a
       14.3 ms seam and would drop a boundary. A high-resolution waitable timer
       (kernel32, Windows 10 1803+) wakes inside the period; the spin tail covers
       the rest. */
    static HANDLE seam_timer = nullptr;
    static bool seam_timer_tried = false;
    if (!seam_timer_tried) {
        seam_timer_tried = true;
        seam_timer = CreateWaitableTimerExW(nullptr, nullptr,
                                            CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                            TIMER_ALL_ACCESS);
        /* dwDesiredAccess, not a fifth create flag: passing 0 makes SetWaitableTimer
           fail with ERROR_ACCESS_DENIED, so the wait below returned at once and the
           spin tail busy-waited the whole remainder of the seam (up to 14 ms per
           frame). Same bug as the presenter's pace timer (run 7909). */
        if (!seam_timer)
            seam_timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }
    if (seam_timer) {
        const LONGLONG remain0 = next.QuadPart - now.QuadPart;
        if (remain0 > 0) {
            LARGE_INTEGER due {};
            due.QuadPart = -((remain0 * 10000000) / freq); /* relative, 100 ns units */
            SetWaitableTimer(seam_timer, &due, 0, nullptr, nullptr, FALSE);
            WaitForSingleObject(seam_timer, INFINITE);
            QueryPerformanceCounter(&now);
        }
        while (next.QuadPart > now.QuadPart)
            QueryPerformanceCounter(&now);
        return;
    }
    while (next.QuadPart > now.QuadPart) {
        const LONGLONG remain = next.QuadPart - now.QuadPart;
        if (remain > freq / 100) { /* >10 ms left: sleep, then spin the tail */
            LONGLONG ms = (remain - freq / 50) * 1000 / freq;
            if (ms < 1)
                ms = 1;
            Sleep(static_cast<DWORD>(ms));
        }
        QueryPerformanceCounter(&now);
    }
}
void HostSetPage(unsigned short page)
{
    (void)page;
    HostRetraceWait();
    HostServiceTimers();
    if (HostPresentEnabled()) {
        HostPresentOpen();
        HostPresentFrame();
    }
    /* The menu waits for a selection: index 0 (the default) is "one pass"
       (g.D1_Loop=0), so after the last part D1_EndText -> StopMusic -> D1_Quit ->
       Halt(0). Index 1 sets D1_Loop=1 and restarts the whole demo from the menu at
       the break, so a run with it never reaches the exit screen.
       ITSDEMO_MENU=1 injects Enter on the default so a headless run plays the demo
       by itself. Without it the menu waits for the user's own keys in the window:
       Up 0x00C8 / Down 0x00D0 / Tab 0x000F move the selection, Left 0x00CB and
       Right 0x00CD do nothing, Enter 0x001C or Space 0x0039 selects, and ESC
       0x0001 leaves the menu (Int10(3) + Halt(0)). */
    /* ITSDEMO_KEYS="<setpage>:<scanhex>,..." replaces the default single Enter so
       a probe run can drive the menu (Down D0 to a row, Enter 1C acts on it,
       Up C8 back to row 0, Enter 1C to exit). Default: one Enter at setpage 150. */
    static const std::vector<std::pair<unsigned, uint16_t>> kSchedule = [] {
        std::vector<std::pair<unsigned, uint16_t>> v;
        const char *p = std::getenv("ITSDEMO_KEYS");
        if (p != nullptr) {
            while (*p != '\0') {
                char *end = nullptr;
                const unsigned long at = std::strtoul(p, &end, 10);
                if (end != p && *end == ':') {
                    char *end2 = nullptr;
                    const unsigned long key = std::strtoul(end + 1, &end2, 16);
                    if (end2 != end + 1)
                        v.push_back({ at, static_cast<uint16_t>(key) });
                    p = (*end2 == ',') ? end2 + 1 : end2;
                } else {
                    ++p; /* malformed entry: skip */
                }
            }
        }
        if (v.empty())
            v.push_back({ 150, 0x001C });
        return v;
    }();
    static const bool menu_auto = [] {
        const char *e = std::getenv("ITSDEMO_MENU");
        return e != nullptr && e[0] == '1';
    }();
    for (auto &s : kSchedule) {
        if (g_setpage_calls != s.first)
            continue;
        if (menu_auto)
            HostInjectKey(s.second);
    }
    ++g_setpage_calls;
    g_setpage_watch = g_setpage_calls;
}
void HostUpdateScreenSize(unsigned short,unsigned short) {}
void HostWaitVBL(void) { HostRetraceWait(); HostServiceTimers(); }
void nosym_1d3d3(void) {}
void nosym_1d4cd(void) {}
/* 5007:1D6D / 5007:1E46: CPU real-mode <-> protected-mode switchers
   (CR0/GDT/IDT manipulation, DPMI int 0x67 on the OSMode==1 path).
   Called by Intr / SetRealIntVec around emulated interrupts; the host
   emulates interrupts directly, so switching is a no-op.
   BUT the switchers also save/restore the caller's DS: the RM-switch stub
   stores DS at cs:0x2 and nosym_49db6 begins with `mov ax,[cs:0x2]; mov
   ds,ax` (file 0x49DB6), so the caller's DS survives Intr even though the
   block's DS slot (DS:0xAA84) is loaded into DS for the simulated RM int.
   Model that save/restore pair here. */
static uint16_t g_saved_caller_ds;
void nosym_49cdd(void) { g_saved_caller_ds = cpu.ds; }
void nosym_49db6(void) { cpu.ds = g_saved_caller_ds; }

