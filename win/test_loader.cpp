/* Loads the unpacked program image into the 16-bit arena and runs nosym_713c.
   .32 modules are read by HostLoad32BitCode from g_module_dir. */

#define _CRT_SECURE_NO_WARNINGS
#include "runtime.h"
#include "calls.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <excpt.h>
#include <exception>
#include <windows.h>
#include <thread>
#include <chrono>
#include <atomic>

const char *g_module_dir = "data\\";

namespace {

/* unpacked_image.bin is the PKLITE-unpacked program image: code segments and the
   initialized DATA segment together. File offset f is arena[f + kImageBase]
   (0x8100 = load segment 0x0810), the same number as the linker's linear address.
   The lifted C++ is the control flow. Code bytes stay in this image because the
   program reads them (embedded tables, immediates it patches). run_from_entry
   copies only the DATA segment into g (catalog 4FAC + 0x0810 = runtime 0x57BC);
   g is zero-initialized, so those static values exist only in this file.
   data\megafile\ is the 78 named members and does not contain this image. */
const uint32_t kImageBase = 0x8100;
const uint32_t kArenaSize = 0x110000;  /* same size as lifted/runtime.cpp arena */

bool load_image(const char *path)
{
    FILE *f = std::fopen(path, "rb");
    if (f == nullptr) {
        std::fprintf(stderr, "cannot open image %s\n", path);
        return false;
    }
    const size_t n = std::fread(arena + kImageBase, 1, kArenaSize - kImageBase, f);
    std::fclose(f);
    g_image_end = kImageBase + static_cast<uint32_t>(n);
    return true;
}

/* A host-side fault is nearly always a lift or allocator bug, so report the exception
   code with the emulated CPU state: cpu.cs identifies the unit that was running. */
int crash_report(unsigned code, _EXCEPTION_POINTERS *ep)
{
    std::fflush(stdout);  /* the trace is fully buffered now */
    std::printf("\nCRASH code=%08X emu cs=%04X ip=%08X ds=%04X es=%04X ss=%04X sp=%04X bp=%04X"
                " ax=%04X bx=%04X cx=%04X dx=%04X esi=%08X edi=%08X"
                " w32=%s de=%d ZeroDivide=%02X"
                " hostRsp=%llX hostRip=%llX\n",
                code,
                static_cast<unsigned>(cpu.cs), g_w32_last_ip, static_cast<unsigned>(cpu.ds),
                static_cast<unsigned>(cpu.es), static_cast<unsigned>(cpu.ss),
                static_cast<unsigned>(cpu.sp), static_cast<unsigned>(cpu.bp.p.lo.w),
                static_cast<unsigned>(cpu.eax.p.lo.w), static_cast<unsigned>(cpu.ebx.p.lo.w),
                static_cast<unsigned>(cpu.cx.p.lo.w), static_cast<unsigned>(cpu.edx.p.lo.w),
                cpu.si.d, cpu.di.d,
                g_w32_last, g_w32_de, static_cast<unsigned>(g.ZeroDivideException),
                ep && ep->ContextRecord ? (unsigned long long)ep->ContextRecord->Rsp : 0ull,
                ep && ep->ExceptionRecord ? (unsigned long long)ep->ExceptionRecord->ExceptionAddress : 0ull);
    std::fflush(stdout);
    return EXCEPTION_EXECUTE_HANDLER;
}

}  // namespace

/* Runs the game from its entry nosym_713c (file 0x713C, CS 0810), with the DOS register state
   that unpack_log.txt records at the end of the PKLITE stub: DS=ES=0800, SS:SP=62ED:6000. */
namespace {
/* TEMP watchdog: if HostSetPage stops advancing (a silent infinite loop in a lifted
   routine), suspend the guest thread and dump its registers, the emulated guest stack
   (the far-call CS chain names the looping function), and the host return-address chain
   as offsets from the image base (map them with the linker .map). */
void StallWatchdog(HANDLE hMain, std::atomic<bool> &stop) {
    unsigned last = 0;
    int stalled = 0;
    while (!stop.load()) {
        std::this_thread::sleep_for(std::chrono::seconds(3));
        if (stop.load())
            break;
        const unsigned cur = g_setpage_watch;
        if (cur == last) {
            if (++stalled < 2)
                continue;
            SuspendThread(hMain);
            CONTEXT ctx {};
            ctx.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
            const BOOL got = GetThreadContext(hMain, &ctx);
            const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
            std::printf("\n=== STALL watchdog: setpage=%u frozen ~6s ===\n", cur);
            std::printf("guest cs=%04X ds=%04X es=%04X ss=%04X sp=%04X bp=%04X "
                        "eax=%08X ebx=%08X ecx=%08X edx=%08X esi=%08X edi=%08X\n",
                        cpu.cs, cpu.ds, cpu.es, cpu.ss, cpu.sp, static_cast<unsigned>(cpu.bp.d),
                        cpu.eax.d, cpu.ebx.d, cpu.cx.d, cpu.edx.d, cpu.si.d, cpu.di.d);
            std::printf("MoverFrames=%04X:%04X IntMF=%04X:%04X Frames=%u\n",
                        g.w_1026, g.MoverFrames, g.w_102e, g.Int_MoverFrames, g.Frames);
            std::printf("guest stack:");
            for (int k = 0; k < 0x60; k += 2) {
                const uint16_t w = *reinterpret_cast<const uint16_t *>(
                    host_ptr32(cpu.ss, static_cast<uint32_t>(cpu.sp) + k));
                if (k % 16 == 0)
                    std::printf("\n  +%02X:", k);
                std::printf(" %04X", w);
            }
            std::printf("\n");
            if (got) {
                std::printf("host rip=%+lld rbp=%+lld rsp=%+lld (base=%p)\n",
                            static_cast<long long>(ctx.Rip - base),
                            static_cast<long long>(ctx.Rbp - base),
                            static_cast<long long>(ctx.Rsp - base),
                            reinterpret_cast<void *>(base));
                uint64_t rbp = ctx.Rbp;
                for (int f = 0; f < 24 && rbp && rbp < 0x7FFFFFFF0000ULL; ++f) {
                    uint64_t next = 0, ret = 0;
                    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(rbp), &next, 8, nullptr) ||
                        !ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<LPCVOID>(rbp + 8), &ret, 8, nullptr))
                        break;
                    std::printf("  frame%02d ret=%+lld\n", f, static_cast<long long>(ret - base));
                    rbp = next;
                }
            }
            std::fflush(stdout);
            ResumeThread(hMain);
            stop.store(true);
            break;
        }
        stalled = 0;
        last = cur;
    }
}
}  // namespace

/* SEH wrapper: no C++ objects in this frame, so __try is allowed (C2712). */
static int RunEntrySeh()
{
    __try {
        nosym_713c();
    } __except (crash_report(GetExceptionCode(), GetExceptionInformation())) {
        return 1;
    }
    return 0;
}

int run_from_entry(const char *image_path, const char *module_dir)
{
    /* Fully buffered: the TEMP traces print tens of thousands of lines, and an
       unbuffered stdout turns every printf into a WriteFile that dominates the
       run (the CAC loop measured ~80% of wall time blocked inside WriteFile).
       crash_report and the scope guard below flush, so nothing is lost. */
    std::setvbuf(stdout, nullptr, _IOFBF, 1u << 20);
    g_module_dir = module_dir;
    if (!load_image(image_path))
        return 1;

    cpu.cs = 0x0810;
    cpu.ds = kDataSeg;
    cpu.es = 0x0800; /* unpack_log: ES=PSP; 4DA00 stores PrefixSeg from ES */
    cpu.ss = 0x62ED;
    cpu.sp = 0x6000;
    cpu.bp.d = 0;
    /* 4D899 matches ParamStr against CS:5923 `/DPMI`. 4D96F writes OSMode=2
       only when that switch is present, AEAA=0, and DPMI INT 2Fh AX=1687. */
    {
        uint8_t *psp = arena + 0x8000;
        static const char kTail[] = " /DPMI";
        psp[0x80] = static_cast<uint8_t>(sizeof(kTail) - 1);
        std::memcpy(psp + 0x81, kTail, sizeof(kTail) - 1);
        psp[0x81 + sizeof(kTail) - 1] = 0x0D;
    }

    /* The image carries the DATA group's static initial values at its own linear address
       (catalog 4FAC + load segment 0x0810 = 0x57BC). g is zero-initialized, so restore them. */
    std::memcpy(&g, arena + (static_cast<uint32_t>(kDataSeg) << 4), sizeof g);
    /* (the Intr reg-block DS slot DS:0xAA84 stays as the image has it (0): the
       RM-switch stubs nosym_49cdd/49db6 save/restore the caller's DS around the
       emulated int, so the slot only sets DS *during* the simulated int) */
    /* INT 33h vector present: nosym_42747 reads it through INT 21h AH=35h. */
    int_vec[0x33].seg = 0xF000;
    int_vec[0x33].off = 0x0000;
    std::set_terminate([] {
        std::printf("TERMINATE: unhandled C++ exception\n");
        std::fflush(stdout);
    });
    /* TEMP watchdog: catch a silent infinite loop (no HostSetPage progress). */
    HANDLE hMain = nullptr;
    std::atomic<bool> wd_stop { false };
    std::thread wd;
    if (const char *e = std::getenv("ITSDEMO_STALLWATCH"); e && e[0] == '1') {
        DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(),
                        &hMain, 0, FALSE, DUPLICATE_SAME_ACCESS);
        wd = std::thread(StallWatchdog, hMain, std::ref(wd_stop));
    }
    /* TEMP (perf measurement): skip the per-write watch chain when asked. */
    if (const char *e = std::getenv("ITSDEMO_NOWATCH"); e && e[0] == '1')
        g_no_watch = 1;
    const int rc = RunEntrySeh();
    wd_stop.store(true);
    if (wd.joinable())
        wd.join();
    if (hMain)
        CloseHandle(hMain);
    if (rc)
        return 1;
    return 0;
}
