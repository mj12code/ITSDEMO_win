# ITSDEMO_win (Into the Shadows character demonstration)

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Windows 11](https://img.shields.io/badge/Windows-11-0078D4?logo=windows&logoColor=white)](https://www.microsoft.com/windows)
[![Created with AI](https://img.shields.io/badge/Created%20with-AI-8A2BE2)](#)

![Erik](Erik.jpg)

Windows host for the ITSDEMO restoration. This tree does not ship `ITSDEMO.EXE`, the unpacked image, MegaFile members, or mechanically lifted sources. You supply your own copy of the demo, then extract and lift locally. If you cannot find `ITSDEMO.EXE`, a recording of the original demo is at https://www.youtube.com/watch?v=5-oR77dC-bc.

A fresh lift names the callee by its public symbol, or `nosym_<file offset>` when the target has no public. Indirect far calls stay `call_far_mem` / `call_far32_mem` and resolve through `lifted/far_targets.cpp`. A DS slot address such as `0x9938` is not a lift start.

## Requirements

- Python 3
- Visual Studio 2026 with the x64 C++ toolset and a Windows SDK
- Network on the first `prepare.py` run, to fetch the official NASM 3.02 win64 `ndisasm.exe`

MSYS is not required.

## Build

1. Place your `ITSDEMO.EXE` in this tree root. The file is gitignored. The host still opens that name for the MegaFile index.

![ITSDEMO.EXE and ITSDEMO.ZIP](Files.png)

This restoration expects these files. A different `ITSDEMO.EXE` will not run.

| File | Size (bytes) | SHA-256 |
| --- | --- | --- |
| `ITSDEMO.ZIP` | 3594900 | `d6e316dc473aff23a0ffdf488ab521b3bbc0a79b214f2d5590090406a6878ced` |
| `ITSDEMO.EXE` | 5595322 | `1bd227b098f4e67a4e4fdf4ec59a57c9a676abccf4b20b72664327477891d546` |

On Windows, verify with PowerShell:

```
Get-FileHash -Algorithm SHA256 .\ITSDEMO.ZIP, .\ITSDEMO.EXE
```

2. Install the Python dependency:

```
pip install -r requirements.txt
```

If `pip` is not on `PATH` (common with the Microsoft Store Python), use the launcher:

```
py -m pip install -r requirements.txt
```

3. Extract, lift, and register sources:

```
python develop/analysis/prepare.py
```

`prepare.py` fetches `ndisasm.exe` into `tools/nasm/` when it is missing, unpacks the PKLITE image to `data/bin/unpacked_image.bin`, extracts MegaFile members to `data/megafile/`, lifts the 16-bit image from entry `0x713C`, lifts the five `.32` modules, writes `lifted/far32_targets.cpp`, keeps the shipped `lifted/dyn_far_*.cpp` slot dispatchers, and updates `lifted/itsdemo_lifted.vcxproj` and `lifted/itsdemo_lifted.vcxproj.filters`. The shipped `lifted/global.h` keeps the DATA field names the handwritten host already uses; a lift adds new accesses without renaming those fields.

4. Build and run:

- Open `itsdemo_win.slnx` and use F5 (startup project `itsdemo_win`, default Release|x64), or
- `python develop/analysis/build_itsdemo_win.py` then `python develop/analysis/run_entry.py`

The host arguments are `data\bin\unpacked_image.bin data\megafile\`.

## Single-function lift

After `prepare.py` has unpacked and extracted:

```
python develop/analysis/decompile_range.py 0x713c
python develop/analysis/lift32.py data/megafile/VRVECLIN.32 --write
```

`decompile_range.py` takes a file offset. It refuses to overwrite a handwritten body. Re-lifting a function restores `call_far_mem` / `call_far32_mem` at the slot sites.

`lift32.py --write` overwrites `lifted/<MODULE>_<OFFSET>.cpp`. A jump into another function's interior becomes a new entry and a tail call, so the `VRVECLIN` walk and drain loops stay connected. `WALL_320` `jmp edx` at `+0x11CD` resolves through the lifted-entry table. `WALL_320` needs the dispatch seeds `1260 14A0 28F0 3D10 50F0 52E0 54D0 5790 5AA0 5D70 6010 6110 6496`, plus `4330` so the plot chain can be merged back into `WALL_320_3D10.cpp`. `VRFLR320` needs `3D00 3F60 41C0 4550 48E0 4A90 4C40 54F0 614C 65EC`. `VRSPR320` needs `1CC0`. `VRVECLIN` needs `2190 79DB 897A 8A4D 8B4E 8CF7`. `SND_MASM` needs `0 34 104 1D0 46C 490`. `prepare.py` passes those seeds and performs the `WALL_320` merge.

## ndisasm search order

1. `NDISASM` environment variable
2. `tools/nasm/ndisasm.exe`
3. `PATH`

## License

This project is licensed under the [MIT License](LICENSE). `ITSDEMO.EXE` and data extracted from it remain under their original copyrights. `tools/nasm/` is BSD-2-Clause.
