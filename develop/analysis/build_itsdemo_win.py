r"""Build itsdemo_win.slnx (Release|x64 + debug symbols).

Release is the everyday config (findings.md "Debug-build wall time"): /O2 everywhere,
/Zi + pdb + map kept, print-debug workflow. Debug|x64 (all /Od, RTC1, cdb-steppable)
and DebugOpt|x64 (host /Od, lib /O2) still build with /p:Configuration=Debug|DebugOpt
on the vcxproj, or Unoptimized|UnoptimizedHost on the slnx, but run the loop
~3.7x / ~1.5x slower.

The solution output is x64\Release\itsdemo_win.exe. Building the vcxproj alone
would set SolutionDir to the project directory, so this script builds the
solution. If MSBuild rejects the .slnx, it rebuilds win\itsdemo_win.vcxproj
with SolutionDir set to the repo root.

Usage:  python develop/analysis/build_itsdemo_win.py [--force]
Run:    python develop/analysis/run_entry.py   (develop/analysis/procedures/build-run.md)
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SLN = ROOT / "itsdemo_win.slnx"
VCX = ROOT / "win" / "itsdemo_win.vcxproj"


def find_vsdev() -> str:
    vswhere = Path(r"C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe")
    if vswhere.is_file():
        proc = subprocess.run(
            [
                str(vswhere),
                "-latest",
                "-products",
                "*",
                "-requires",
                "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                "-property",
                "installationPath",
            ],
            capture_output=True,
            text=True,
        )
        inst = proc.stdout.strip()
        if inst:
            cand = Path(inst) / "Common7" / "Tools" / "VsDevCmd.bat"
            if cand.is_file():
                return str(cand)
    fallback = Path(r"C:\Program Files\Microsoft Visual Studio\18\Professional\Common7\Tools\VsDevCmd.bat")
    if fallback.is_file():
        return str(fallback)
    raise SystemExit("VsDevCmd.bat not found (install Visual Studio 2026 x64 C++ tools)")


def leftover_pids() -> list[str]:
    """itsdemo_win.exe still running means MSBuild cannot write the exe (LNK1168)."""
    out = subprocess.run('tasklist /FI "IMAGENAME eq itsdemo_win.exe" /NH /FO CSV',
                         shell=True, capture_output=True, text=True).stdout
    pids = []
    for line in out.splitlines():
        parts = [p.strip('"') for p in line.split('","')]
        if len(parts) >= 2 and parts[0].lower() == "itsdemo_win.exe":
            pids.append(parts[1])
    return pids


def msbuild(target: Path, extra: str) -> subprocess.CompletedProcess[str]:
    vsdev = find_vsdev()
    cmd = (
        f'call "{vsdev}" -arch=x64 -host_arch=x64 && '
        f'msbuild "{target}" /p:Configuration=Release /p:Platform=x64 '
        f"{extra} /nologo /v:q /clp:ErrorsOnly"
    )
    return subprocess.run(cmd, cwd=ROOT, shell=True, capture_output=True, text=True,
                          encoding="utf-8", errors="replace")


def show(proc: subprocess.CompletedProcess[str]) -> str:
    text = (proc.stdout + proc.stderr).strip()
    print("rc", proc.returncode)
    for line in text.splitlines()[:60]:
        print(line)
    return text


if "--force" not in sys.argv:
    pids = leftover_pids()
    if pids:
        print("leftover itsdemo_win.exe PID(s): " + ", ".join(pids))
        print("the build would fail with LNK1168. Stop them first: Stop-Process -Id <PID>")
        sys.exit(2)

proc = msbuild(SLN, "")
text = show(proc)
if proc.returncode != 0 and "error C" not in text and "error LNK" not in text:
    print(f"msbuild rejected {SLN.name}; rebuilding {VCX.name} with SolutionDir")
    proc = msbuild(VCX, f'/p:SolutionDir="{ROOT}\\\\"')
    show(proc)
sys.exit(proc.returncode)
