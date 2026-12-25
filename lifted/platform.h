#pragma once

/*
 * Platform replacement functions. The only place where the handwritten src
 * bodies meet the host. src bodies include this header and no develop/host/ header.
 * Only the declarations are here; the implementations live in develop/host/ and are
 * a separate job.
 *
 * Naming:
 *   - A replaced EXE function (win32, PM, PMUtil, PMPlay): Host + the EXE
 *     public name, e.g. HostHaltMsg replaces HaltMsg.
 *   - A device primitive shared by several EXE functions (directx, audio):
 *     Host + the action, e.g. HostSetPalette.
 *   - A drop function has no entry here.
 */

#include <cstddef>
#include <cstdint>

/* Decoded image from HostLoadIFF256. pixels is 8-bit, width * height bytes. */
struct PlatformImage {
    uint16_t width;
    uint16_t height;
    const uint8_t *pixels;
    void *handle;
};

/* PM Halt: ends the process with the exit code. */
void HostHalt(unsigned code);

/* PM HaltMsg: prints a Pascal string (length byte, then text) and a newline. Does not end the process. */
void HostHaltMsg(const unsigned char *text);

/* PMUtil AddTimerProc: flags byte, divisor longint, callback far pointer seg:off. */
void HostAddTimerProc(uint8_t flags, uint32_t divisor, uint16_t seg, uint16_t off);

/* PMUtil RemoveTimerProc: callback far pointer seg:off, the same pair AddTimerProc registered. The EXE routine is at file 0x42E95 (retf 4). The host removes that timer entry. */
void HostRemoveTimerProc(uint16_t seg, uint16_t off);

/* Service the AddTimerProc table: far-call the due callbacks. The real
   machine runs this from the IRQ0 ISR; the host calls it at guest re-entry
   points and from D1_Time, the only seam for pure spin-waits on D1_Time. */
void HostServiceTimers(void);

/* PMUtil Reset: rec_seg:rec_off is the Pascal file record; recsize is the Reset argument (1 binary, 2 text). The host opens the file and keeps the status for IOResult. */
void HostReset(uint16_t rec_seg, uint16_t rec_off, uint16_t recsize);

/* PMUtil IOResult: returns the last I/O status and clears it. The status is the one HostReset keeps. */
uint16_t HostIOResult(void);

/* PMUtil BlockRead: reads count bytes (longint) from the file into buf and advances the record position. Does nothing while the status is nonzero. */
uint32_t HostBlockRead(uint8_t *file_record, uint8_t *buf, uint32_t count);

/* Turbo Pascal text ReadLn (55B0:0A44): reads one line from the file into the short
   string at str (length byte at str[0], then text), and advances the record position
   past the line. Proven from the lifted wrapper (file 0x4E444, retf 6): maxlen (bp+6)
   is the string capacity, the string far pointer is bp+8 (offset) / bp+0xA (segment),
   and the file record far pointer is bp+0xC / bp+0xE. The lifted ReadLn delegates
   to 55B0:0A67. HostReadLn remains for a host-side line read: a line ends at CR,
   LF, or end of file, and a CR immediately followed by an LF is consumed as one
   terminator. Characters beyond maxlen are dropped but the line is still
   consumed. Does nothing while the status is nonzero. */
void HostReadLn(uint8_t *file_record, uint8_t *str, uint16_t maxlen);

/* Turbo Pascal text eof (55B0:0B6F): returns nonzero when the record position has
   reached the file size (the absolute longint at +0x1C). The lifted wrapper returns
   the value in AL; the caller tests AL itself, so no flags are modeled. */
int HostEof(uint8_t *file_record);

/* PMUtil Close: closes the DOS handle at word 0 of the Pascal file record. Does nothing while the status is nonzero; a DOS error is kept as the status for IOResult. */
void HostClose(uint8_t *file_record);

/* PMUtil FileSize: file_record is the Pascal file record (far pointer). Returns DX:AX, DX high: the absolute value of the longint at record offset +0x1C (the size field HostReset sets). */
uint32_t HostFileSize(uint8_t *file_record);

/* PMUtil FilePos: file_record is the Pascal file record (far pointer). Returns DX:AX, DX high: the longint at record offset +0x10. Whether the host keeps the record position there is unknown. */
uint32_t HostFilePos(uint8_t *file_record);

/* PMUtil Seek: file_record is the Pascal file record (far pointer); position is the absolute longint argument. Proven from the EXE bytes (file 0x4368C, retf 8): a negative position becomes 0, and a position above the absolute size (the longint at +0x1C, FileSize) becomes that size. The delta from the current position (FilePos) is then passed to RelSeek (HostRelSeek). The host does the clamp and the calls. */
void HostSeek(uint8_t *file_record, uint32_t position);

/* PMUtil RelSeek: file_record is the Pascal file record (far pointer); offset is the longint argument, relative to the current position. Proven from the EXE bytes (file 0x43706, retf 8): does nothing while the status kept for IOResult is nonzero. Otherwise the offset is clamped so that the dword at +0x10 plus offset stays between 0 and the size (the absolute longint at +0x1C, FileSize). A zero clamped offset does nothing more. Otherwise MS-DOS 42h with AL 1 is called on the handle at word 0 of the record. On carry the DOS error AX is kept as the status and +0x10 is not changed; otherwise the clamped offset is added to the dword at +0x10. The dword at +0x10 is the position that RelSeek advances. The CX high word is computed by 55B0:0EEC from the longint; its effect is unknown, so the host takes the longint as the offset. */
void HostRelSeek(uint8_t *file_record, uint32_t offset);

/* PMUtil SeekIFFBlock: chunk_id is the 4-byte chunk ID value (read at its address on the stack, bp+6). file_record is the Pascal file record (far pointer). Returns DX:AX, DX high: the size of the first chunk whose 4 ID bytes equal chunk_id, rounded up to an even count. Proven from the EXE bytes (file 0x4380B, retf 8): each chunk header is 8 bytes (ID, then a big-endian size) read by BlockRead; the size is rounded up to even; a chunk that does not match is skipped with RelSeek by that size. Nothing is read while the status kept for IOResult is nonzero, and the result is 0 then. When the dword at DS:1B76 and the one at DS:1B78 are both zero, the status is set to 0x64 and the result is 0. The meaning of DS:1B76 and DS:1B78 is unknown. The host does the reads, the seeks, and the status. */
uint32_t HostSeekIFFBlock(const uint8_t *chunk_id, uint8_t *file_record);

/* PMUtil ResizeDOSMem: var_ptr is the host address of the far pointer variable (offset word, then segment word) that holds the block; size is the new size, a dword. Returns the Boolean for AL. Proven from the EXE bytes (file 0x41E4C, retf 8): when the variable's dword is 0, the result is GetDOSMem(var, size). Otherwise the current block size (GetSegLen, DX:AX) is compared with size (high word signed, low word unsigned); when it is greater, ShrinkDOSMem(var, size) is called and the result is 1. When it is not greater, GetDOSMem(temp, size) allocates a new block; if that returns 0 the result is 0. On success the current size bytes are copied to temp with Move32, FreeDOSMem(var) releases the old block, the variable is set to temp, and the result is 1. The meaning of the GetSegLen result as a byte count and the Move32 argument layout are unknown. */
uint8_t HostResizeDOSMem(uint8_t *var_ptr, uint32_t size);

/* PMUtil Load32BitCode: name is the Pascal file name (far pointer, offset at bp+6, segment at bp+8); out is the output record (far pointer, offset at bp+0xa, segment at bp+0xc). Returns AX. Proven from the EXE bytes (file 0x43D53, retf 8): an IOResult of nonzero after Reset returns 0x64 with nothing else done; GetDOSMem of 0 returns 1 after the file is closed; otherwise the file is read into the buffer, closed, out gets words 0, 0 and the buffer segment at +4, and the result is 0. The GetAdr and SetSeg calls after the read (PM, drop) are not in this call; the host does the selector for the buffer. */
uint16_t HostLoad32BitCode(const unsigned char *name, uint8_t *out);

/* PMUtil FileExist: name is the Pascal string (length byte, then text). Returns nonzero when the file opens with no error, and closes it. Does nothing and returns 0 while the status kept for IOResult is nonzero. Otherwise the open attempt clears the status, as IOResult does. */
int HostFileExist(const unsigned char *name);

/* PMUtil HexValue: text is the Pascal string (length byte, then text), far pointer. Returns DX:AX, DX high: the longint parsed from text. Proven from the EXE bytes (file 0x44BE9, retf 4): a '-' as the first character negates the result; each later character is looked up in the string at 55B0:3498 (read by 55B0:0FC9, 0 when not found), value = value * 16 + (position - 1); a character not found sets the length to 0 and stops the parse. The digit string content and the effect of 55B0:2092, 55B0:103A and 55B0:0E09 are unknown. */
uint32_t HostHexValue(const unsigned char *text);

/* PMUtil Readkey: no arguments. Returns the character in AL. Proven from the EXE bytes (file 0x426CF, retf): the call waits while the keyboard buffer pointers g.KBP1 and g.KBP2 are equal; then it reads the key with Scankey and converts it with Convkey (AX argument, AL result). The wait and the key source are the host's job. */
uint8_t HostReadkey(void);

/* PMUtil InitMouse: registers the mouse event handler with mask event_mask (INT 33h AX=0Ch). handler_off is the code offset 0x1111 of the EXE routine at file 0x42851; that routine is a callback, not a call, and its segment is not proven, so the host does not run it yet. */
void HostInitMouse(uint16_t event_mask, uint16_t handler_off);

/* PMUtil DetectJoystick: reads the joystick port 0x201 and returns the button word: bit 0 when port bits 0 and 1 are both clear, bit 1 when bits 2 and 3 are both clear. The host does the port trigger, the timing wait, and the port reads. The EXE's calibration step (near call with DS:A804) is not part of this call. */
uint16_t HostDetectJoystick(void);

/* PMUtil DOSMaxAvail: largest DOS block; the value is DX:AX with DX high. */
uint32_t HostDOSMaxAvail(void);

/* PMUtil LoadIFF256: opens the IFF/PBM file named by the Turbo Pascal string at
   name_seg:name_off and decodes it at dest_seg:0 with row pitch stride.
   Proven from the EXE bytes (file 0x46F61, enter 0x21a0, retf 0xc): the six
   words at bp+6..bp+0x10 are the destination row stride, destination segment,
   height, width, name offset and name segment (a far pointer is pushed segment
   first, then offset). The body copies the name into the frame at bp-0x100,
   Assigns (0x55B0:0x0BAB) and Resets (0x4315B) it, seeks to 0, calls
   SeekIFFBlock (0x4380B) with the chunk id at DS:1BA4, BlockReads two words and
   swaps the bytes of each (BMHD width and height, big-endian), clamps them
   against the caller's width (bp+0xC) and height (bp+0xA), RelSeeks past the
   rest of BMHD, then calls SeekIFFBlock again with the id at DS:1BA8. It reads
   the BODY in 0x2000-byte blocks (DS:1B76/1B78 count the bytes left in the
   chunk) and runs a ByteRun1 decoder that writes width bytes per row at
   dest_seg:0, skips the rest of each source row, and advances the destination by
   (stride - width) between rows; the end pointer is stride * height
   (0x4707E..0x47091). The host does all of that and returns 0 on success or
   nonzero on failure. */
int HostLoadIFF256(uint16_t name_seg, uint16_t name_off, uint16_t width,
                   uint16_t height, uint16_t dest_seg, uint16_t stride);

/* Frees what HostLoadIFF256 allocated for image. */
void HostFreeIFF(PlatformImage *image);

/* PMVMM ClearVMM: no arguments. Resets the swap-file state of the EXE's VMM (close of the swap file, table reset, slot release). The host does the work; the EXE routine is at file 0x39BE7. */
void HostClearVMM(void);

/* PMVMM AddVMMFile: number is the word argument (0 for LoadConstruction); name is the Pascal file name (far pointer, the EXE builds h:\maps\ + name + .SWP); out is the far pointer the caller passes last (the EXE routine is at file 0x39D3E, retf 0xA). Returns AX. Whether the host writes out is unknown. */
uint16_t HostAddVMMFile(uint16_t number, const unsigned char *name, uint8_t *out);

/* DirectX: presents the framebuffer to the screen. */
void HostScreenPresent(void);

/* DirectX: sets one DAC entry; r, g, b are 6-bit values. */
void HostSetPalette(uint8_t index, uint8_t r, uint8_t g, uint8_t b);

/* DirectX: sets the 256-entry DAC from rgb768, 768 bytes of RGB triples (SetPal256 source). The bytes are passed unchanged; the host applies them to the DAC. */
void HostSetPal256(const uint8_t *rgb768);

/* PROGRAM InitGraphMode (file 0x668): switches the display to the mode the EXE asks for. The EXE compares g.NewGraphMode (DS:0xF9E) with g.GraphMode (DS:0xF3E) and g.NewScreenSize (DS:0xFA0) with g.ScreenSize (DS:0xF8A) and DS:0xF8C, and when they differ it selects a mode, stores the new g.GraphMode and size words, and ends with a near call to UpdateScreenSize. The host owns the mode table and the framebuffer. */
void HostInitGraphMode(void);

/* PROGRAM UpdateScreenSize (file 0x365): recomputes the screen geometry after a mode change. The EXE passes the two size words at bp+8 and bp+0xa (bp+4 and bp+6 are also read; their meaning is unknown). The host resizes the framebuffer and owns the geometry fields the EXE stores (DS:0x1130, g.ScreenYMax, DS:0x6620..0x665e, and the [es:di+0xca4..0xcaa] block). */
void HostUpdateScreenSize(uint16_t size1, uint16_t size2);

/* PMUtil WaitVBL (file 0x4596A, retf): waits for one vertical retrace. The EXE polls port 0x3DA bit 3 (clear, then set), consumes the retrace counter at DS:0x1B84 that the vertical-interrupt callback increments, and stores 1 in g.Frames (DS:0x1B3E) when no retrace had been counted. The host owns the retrace wait and the counter. */
void HostWaitVBL(void);

/* PMUtil SetPage: page is the word argument (bp+6). Proven from the EXE bytes (file 0x459A2, retf 2): after the vertical retrace wait, page is written to CRTC 0Ch (high byte) and 0Dh (low byte), the display start address. The host shows the page at that start address from the next retrace. The retrace polls and the interrupt-off section are the host's job. */
void HostSetPage(uint16_t page);

/* PM_VESA VESA_SetMode: mode_bx is the BX value the EXE passes to INT 10h AX=4F02, (arg & 0xFF) + 0x100, where arg is the word argument (bp+6). Returns nonzero when the EXE's BIOS result AX is 0x004F, the value the EXE returns in AL. The host does the mode set in place of the INT 10h call. */
uint8_t HostVESA_SetMode(uint16_t mode_bx);

/* PMPlay SetMasterVol: volume is the word argument (bp+6), clamped to 0..0xFF before the call. Proven from the EXE bytes (file 0x3CC23, retf 2): the clamp is signed. The EXE stores the volume in the far struct at DS:A1D8 + 0x14C6 and calls the driver only when the flag at +0x14C8 and the driver bit at +0xE are set; that struct and the driver calls are not modeled, so the host takes the clamped volume. */
void HostSetMasterVol(uint16_t volume);

/* PMPlay FreeMusic: no arguments. The EXE routine is at file 0x3A8E7 and returns with retf (no argument bytes). The host releases the music state. */
void HostFreeMusic(void);
