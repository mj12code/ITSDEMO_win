#include "runtime.h"
#include "calls.h"

/* Indirect far-call targets, keyed by the runtime CS:IP stored in the pointer
   slot. Add an entry here whenever a lifted function becomes the target of a
   call far [mem] (see develop/analysis/call_far_at.md for the slot survey). */
FarFn lookup_far_target(uint16_t cs, uint16_t ip)
{
    struct Entry {
        uint16_t cs;
        uint16_t ip;
        FarFn fn;
    };
    static const Entry table[] = {
        /* ForAllWallsDo (33FC:337C) proc argument, pushed by LoadConstruction
           (2773 family): far ptr 2773:0057 / 2773:02B2 at SS:bp+0xA. Both are
           wall-node handlers with retf 8 (they clean 4 of the walker's 6
           pushed words; the walker then pops the saved gs/si pair). */
        {0x2773, 0x0057, nosym_1f687}, /* file 0x1F687: RenderWall gate + map slot */
        {0x2773, 0x02B2, nosym_1f8e2}, /* file 0x1F8E2: text wall bounds check */
        /* ViewVolume camera-point proc passed to ForAllCameraPointsDo (33FC:3476)
           as its SS:bp+0x6 far ptr argument. */
        {0x29FE, 0x0239, nosym_22119}, /* file 0x22119: view-volume frustum test + VP slot write */
        /* VG callback slots DS:0x9934-0x9954 (VG struct at DS:0x9920), filled by
           VRW_TweakInit (2538:11AF) from a per-mode table. 9934/9938 are the
           same CS:IP in both mode bands; the others have one target per band. */
        {0x2538, 0x0000, nosym_1d280}, /* file 0x1D280: VG+0x14, both mode bands */
        {0x2538, 0x0BFA, nosym_1de7a}, /* file 0x1DE7A: VG+0x18, both mode bands */
        {0x2538, 0x06EA, nosym_1d96a}, /* file 0x1D96A: VG+0x1C text draw, modes 0-2 */
        {0x2538, 0x09A8, nosym_1dc28}, /* file 0x1DC28: VG+0x1C text draw, modes 3-6 */
        {0x2538, 0x0F1E, nosym_1e19e}, /* file 0x1E19E: VG+0x20, modes 0-2 */
        {0x2538, 0x107B, nosym_1e2fb}, /* file 0x1E2FB: VG+0x20, modes 3-6 */
        {0x2538, 0x0F80, nosym_1e200}, /* file 0x1E200: VG+0x24, modes 0-2 */
        {0x2538, 0x10C7, nosym_1e347}, /* file 0x1E347: VG+0x24, modes 3-6 */
        {0x2538, 0x1008, nosym_1e288}, /* file 0x1E288: VG+0x28, modes 0-2 */
        {0x2538, 0x1131, nosym_1e3b1}, /* file 0x1E3B1: VG+0x28, modes 3-6 */
        {0x2538, 0x02B3, nosym_1d533}, /* file 0x1D533: VG+0x2C, modes 0-2 */
        {0x2538, 0x045B, nosym_1d6db}, /* file 0x1D6DB: VG+0x2C, modes 3-6 */
        {0x2538, 0x0E2D, nosym_1e0ad}, /* file 0x1E0AD: VG+0x34, modes 0-2 */
        {0x2538, 0x0EAB, nosym_1e12b}, /* file 0x1E12B: VG+0x34, modes 3-6 */
        /* RedrawProc DS:0x2CA2. Proven stores write 193B:068F / 193B:203C /
           193B:212B; later stores load AX/DX from data (unknown). */
        {0x193B, 0x068F, nosym_1193f}, /* file 0x1193F */
        {0x193B, 0x203C, nosym_132ec}, /* file 0x132EC */
        {0x193B, 0x212B, nosym_133db}, /* file 0x133DB */
        /* Turbo Pascal RTL: the standard Input/Output records (DS:B0C2 / DS:B1C2)
           get their open method at record+0x10 = 55B0:1135 during RTL init
           (nosym_4da00 -> nosym_4e06b/nosym_4e070 -> nosym_4e101). */
        {0x55B0, 0x1135, nosym_4eb35}, /* file 0x4EB35: RTL file-open worker */
        /* Text RTL near readers dispatched by 55B0:07A0 call_near_ax.
           ReadLn 55B0:0A44 sets AX=0x0A67; 55B0:08A4 sets AX=0x08C2;
           Eof 55B0:0B6F sets AX=0x0B86. */
        {0x55B0, 0x0A67, nosym_4e467}, /* file 0x4E467 */
        {0x55B0, 0x08C2, nosym_4e2c2}, /* file 0x4E2C2 */
        {0x55B0, 0x08D7, nosym_4e2d7}, /* file 0x4E2D7: CR at buffer end, next call skips LF */
        {0x55B0, 0x0B86, nosym_4e586}, /* file 0x4E586 */
        /* RTL file-write worker (TextRec+0xC method): registered into the text
           file's method slots by the RTL open path; the mouse-init path in
           nosym_4585e writes through DS:B1D6 -> 55B0:0742 (INT 21h AH=40). */
        {0x55B0, 0x0742, nosym_4e142}, /* file 0x4E142: RTL file-write worker */
        /* Timer callback registered by CharacterDemo1 through AddTimerProc
           (win32 variant, file 0x42DBA -> HostAddTimerProc): D1_TickTock
           (file 0x58C9) bumps the D1_TickTockTime dword DS:29D6/29D8. The
           host timer model far-calls it at ~67 Hz (divisor 0x4590). */
        {0x0810, 0x58C9, D1_TickTock},
        /* StartVertInt's vertical tick callback (registered through the same
           AddTimerProc, divisor 0x2000 -> ~146 Hz): bumps DS:1B84 and the
           Tick dword DS:1B3A that SetPage/WaitVBL measure. */
        {0x4984, 0x41B0, nosym_458f0},
        /* Text-file refill method HostReset writes at record +0x14 and +0x18.
           file 0x42F4E, runtime 4984:180E. */
        {0x4984, 0x180E, nosym_42f4e},
        /* The CharacterDemo1 scene loop's per-frame engine call
           `call far [ds:0x26]`. The EXE hardcodes the slot (file 0x7D30:
           mov ax,5 / mov dx,0F97h / mov [0x26],ax / mov [0x28],dx), so the
           target is the plain paragraph selector 0F97:0005 = linear 0x7875,
           the MOVIE unit entry after the MOVIE_Dummy stub (open_items said
           0F97:0000 = MOVIE_Dummy; the demo overwrites the slot with +5). */
        {0x0F97, 0x0005, MOVIE_FrameProc},
        /* RndProc (DS:93C4): TVR_Init's PIC trick (call+0 / pop bx /
           mov eax,[cs:bx-0xa]) stores the operand of the `call far 55B0:19F0`
           at file 0x179, i.e. the Triton RNG nosym_4f3f0 (retf 2: it cleans
           the scale word; the call sites in VRWD_LightManager pop si). */
        {0x55B0, 0x19F0, nosym_4f3f0},
        /* Timer callback registered through AddTimerProc (divisor 0x2000 ->
           ~146 Hz): 1D81:0C77 is a pushad / push es,fs,gs wrapper (file
           0x16387) that near-calls the movement driver nosym_161d5 (file
           0x161D5; TVR.MAP names 0AD5H "VR_ObjDr"). It pumps Keypressed/
           Scankey and ReadJoystick* into the PEB queue and advances
           Int_MoverFramesLeft / Int_MoverTicks every tick. */
        {0x1D81, 0x0C77, nosym_16387},
        /* Object-procedure handlers. InitObjectProcedures (11EA:11D6, file 0xAF76)
           fills the 0xCC-byte object record's far slots +0x2A/+0x2C (run),
           +0x2E/+0x30 and +0x3A/+0x3C from the object type word +0x12; every
           handler is 11EA:xxxx in the block file 0x9DA0-0xAF75 and takes the
           object number (retf 2; the +0x3A slot handler takes two words).
           VROBJ_RunActiveObjects (3C19:04F7) calls +0x2A when its cs word is
           nonzero. */
        {0x11EA, 0x0000, nosym_9da0}, /* file 0x9DA0: +0x3A slot, type 0x1 / 0xFF */
        {0x11EA, 0x001B, nosym_9dbb}, /* file 0x9DBB: run, type 0x100-0x1FF (player/camera) */
        {0x11EA, 0x0183, nosym_9f23}, /* file 0x9F23: run, type 0x10 */
        {0x11EA, 0x01D7, nosym_9f77}, /* file 0x9F77: run, type 0x11 */
        {0x11EA, 0x054D, nosym_a2ed}, /* file 0xA2ED: +0x2E slot, type 0x12 */
        {0x11EA, 0x05A6, nosym_a346}, /* file 0xA346: run, type 0x12 */
        {0x11EA, 0x093B, nosym_a6db}, /* file 0xA6DB: +0x2E slot, type 0x13 */
        {0x11EA, 0x09CF, nosym_a76f}, /* file 0xA76F: run, type 0x13 */
        {0x11EA, 0x0F46, nosym_ace6}, /* file 0xACE6: run, type 0x20 */
        {0x11EA, 0x115B, nosym_aefb}, /* file 0xAEFB: run, type 0x18 */
        {0x11EA, 0x11C4, nosym_af64}, /* file 0xAF64: run, type 0xFF */
        /* ForAllCameraPointsDo (33FC:3476) proc argument pushed by
           nosym_26e53+0xC33: far ptr 2EB9:0065 (file 0x26AF5, the unit entry
           after VSRVC_FrameInit). It takes the camera-point index (retf 2). */
        {0x2EB9, 0x0065, nosym_26af5},
        /* ForAllCameraPointsDo proc pushed by nosym_2751f: far ptr 2EB9:06F9
           (file 0x27189). Same shape as nosym_26af5: the camera-point index,
           retf 2. */
        {0x2EB9, 0x06F9, nosym_27189},
        /* Object-type record (DS:98D8 table, 0xCC bytes each) field +0x32, the
           draw proc VSRVC_DrawObject calls through SS:bp-0x8 after reading
           mem32(rec+0x32). InitObjectProcedures fills it with 13BF:19CB
           (file 0xD4BB) for object types 0x0000-0x00FF. Four words pushed,
           retf 8. */
        {0x13BF, 0x19CB, VRAC_AnimProc_Intelligent},
        /* ---- PMSound driver objects (runtime CS 0x4528 = file 0x3D180).
           The driver far ptr is Song+0x14C2, its vtable ptr is [driver+0x16];
           call sites use call far [di+off]. Vtable contents are the DATA
           initial values dumped in develop/analysis/map/pmsound.md. ---- */
        /* SB-driver object DS:A1DC (SB_Driver), vtable DS:18F8 */
        {0x4528, 0x05A2, nosym_3d722}, /* vtable +08 init */
        {0x4528, 0x08C1, nosym_3da41}, /* vtable +0C */
        {0x4528, 0x09EB, nosym_3db6b}, /* vtable +10 */
        {0x4528, 0x0AA8, nosym_3dc28}, /* vtable +14 */
        {0x4528, 0x0BBD, nosym_3dd3d}, /* vtable +18 */
        /* core object DS:A20A (SB_Digi), vtable DS:1914 */
        {0x4528, 0x01AF, nosym_3d32f}, /* vtable +08 */
        {0x4528, 0x01CD, nosym_3d34d}, /* vtable +0C */
        {0x4528, 0x0CD8, nosym_3de58}, /* vtable +10 start (SB16 check) */
        {0x4528, 0x0F5D, nosym_3e0dd}, /* vtable +14 stop */
        {0x4528, 0x1077, nosym_3e1f7}, /* vtable +18 */
        {0x4528, 0x11DF, nosym_3e35f}, /* vtable +1C */
        {0x4528, 0x15EA, nosym_3e76a}, /* vtable +20 */
        {0x4528, 0x12F7, nosym_3e477}, /* vtable +24 */
        {0x4528, 0x1470, nosym_3e5f0}, /* vtable +28 */
        /* Mix_Wave object DS:A29A, vtable DS:19CC (the driver this demo uses) */
        {0x4528, 0x39D9, nosym_40b59}, /* vtable +08 init */
        {0x4528, 0x3AD7, nosym_40c57}, /* vtable +0C */
        {0x4528, 0x3B73, nosym_40cf3}, /* vtable +10 start */
        {0x4528, 0x3D35, nosym_40eb5}, /* vtable +14 stop */
        {0x4528, 0x3D76, nosym_40ef6}, /* vtable +18 */
        {0x4528, 0x3DE2, nosym_40f62}, /* vtable +1C */
        {0x4528, 0x3E4A, nosym_40fca}, /* vtable +20 (Song+0x14C2 chain [di+0x20]) */
        {0x4528, 0x3E6E, nosym_40fee}, /* vtable +24 */
        {0x4528, 0x3F87, nosym_41107}, /* vtable +28 */
        {0x4528, 0x3FA7, nosym_41127}, /* vtable +2C */
        {0x4528, 0x3FDB, nosym_4115b}, /* vtable +30 */
        /* timer trampoline pushed by nosym_40cf3 / nosym_40eb5 (AddTimerProc) */
        {0x4528, 0x3905, nosym_40a85},
        /* GUS object DS:A270, vtable DS:1964 (unused by this demo; ctor chain) */
        {0x4528, 0x2B7A, nosym_3fcfa},
        {0x4528, 0x2CB7, nosym_3fe37},
        {0x4528, 0x2CE0, nosym_3fe60},
        {0x4528, 0x2D90, nosym_3ff10},
        {0x4528, 0x2DCE, nosym_3ff4e},
        {0x4528, 0x2E04, nosym_3ff84},
        {0x4528, 0x2EC2, nosym_40042},
        {0x4528, 0x2F0E, nosym_4008e},
        {0x4528, 0x2FDE, nosym_4015e},
        {0x4528, 0x308F, nosym_4020f},
        {0x4528, 0x30B9, nosym_40239},
        /* None object DS:A2F8, vtable DS:1A1C (unused; ctor chain) */
        {0x4528, 0x00C6, nosym_3d246},
        {0x4528, 0x00EF, nosym_3d26f},
        {0x4528, 0x4387, nosym_41507},
        {0x4528, 0x43C8, nosym_41548},
        {0x4528, 0x43ED, nosym_4156d},
        {0x4528, 0x0131, nosym_3d2b1},
        {0x4528, 0x0138, nosym_3d2b8},
        {0x4528, 0x013F, nosym_3d2bf},
        {0x4528, 0x0146, nosym_3d2c6},
        {0x4528, 0x014D, nosym_3d2cd},
        {0x4528, 0x0154, nosym_3d2d4},
        /* DS:1A00 vtable (object DS:A2D4), +08 already registered above */
        {0x4528, 0x0057, nosym_3d1d7},
        {0x4528, 0x0079, nosym_3d1f9},
        {0x4528, 0x0080, nosym_3d200},
        {0x4528, 0x0087, nosym_3d207},
        /* ---- Startup procs registered through AddStartupProc (DS:AB8E table,
           count DS:1F52) and dispatched by the chain runner nosym_4afd7
           (fall-through inside GoProtected at file 0x4AFD7). Registrars run
           from the main init nosym_713c. */
        {0x274B, 0x0232, nosym_1f5e2}, /* file 0x1F5E2: GetDOSMem(DS:2CF4,0x140) + zero */
        {0x4528, 0x450D, nosym_4168d}, /* file 0x4168D: PMSound driver-object ctor chain */
        {0x4984, 0x666B, nosym_47dab}, /* file 0x47DAB: heap-init island (AddExitProc, Move32 heap split, trig tables) */
        {0x422F, 0x2DDC, nosym_3cfcc}, /* file 0x3CFCC: PMPlay startup proc (GetDOSMem Song -> DS:A1D8, defaults incl. rate 44100) */
    {0x422F, 0x25F2, nosym_3c7e2}, /* file 0x3C7E2: PMPlay song service tick (0x10000/tempo added to the song time dword); called from the PMSound service pump */
    };
    for (const Entry &e : table) {
        if (e.cs == cs && e.ip == ip)
            return e.fn;
    }
    return nullptr;
}
