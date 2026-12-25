r"""Run the lifted host at the entry point, with the known traps already handled.

Usage:
    python develop/analysis/run_entry.py                      # window open, the menu waits for
                                                      # your keys, runs until it ends
    python develop/analysis/run_entry.py --seconds 150        # cut the run at 150 s
    python develop/analysis/run_entry.py --menu --headless --wav --trace    # probe run

What this enforces (develop/adr/0012):
  - the exe is x64\Release\itsdemo_win.exe (Release + /Zi debug symbols: the
    everyday config; Debug = all /Od for cdb, DebugOpt = host /Od + lib /O2).
    Visual Studio F5 uses the same arguments and writes x64\Debug or x64\Release.
  - a leftover itsdemo_win.exe process is reported before running (it holds the exe and
    can be an infinite loop writing a huge log).
  - no time cap by default: the host decides when the run ends (one pass ends at
    Halt(0); the menu's Loop item runs until the window is closed). Without --seconds
    the infinite-loop guard is --max-log (default 200 MB of log).
  - the log goes to tmp\entry_runNN.txt, numbered by a monotonic counter
    (tmp\entry_run.last) so deleting old logs never reuses a number, and the tail
    plus marker counts are printed instead of reading the whole file.
  - the ITSDEMO_* environment is NOT inherited: a leftover variable silently changes
    the trajectory (run 7915 kept ITSDEMO_RETRACE=0). --inherit-env opts back in,
    --env NAME=VALUE adds one, and --menu / --headless / --wav / --trace set the usual
    probe variables. develop/analysis/env.md lists every variable and its default.
"""
import argparse
import os
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
EXE = ROOT / "x64" / "Release" / "itsdemo_win.exe"
TMP = ROOT / "tmp"
COUNTER = TMP / "entry_run.last"
MARKERS = ("ARENA OOB", "BadTag", "SLOT CLOBBER", "STUB", "TEMP WRITE", "HostHalt")


def leftover_pids() -> list[str]:
    out = subprocess.run('tasklist /FI "IMAGENAME eq itsdemo_win.exe" /NH /FO CSV',
                         shell=True, capture_output=True, text=True).stdout
    pids = []
    for line in out.splitlines():
        parts = [p.strip('"') for p in line.split('","')]
        if len(parts) >= 2 and parts[0].lower() == "itsdemo_win.exe":
            pids.append(parts[1])
    return pids


def next_log() -> Path:
    """Simple increment: tmp\\entry_run.last holds the last number used, so deleting
    old logs cannot reuse a number a document still refers to. The file scan only
    raises the counter (a manually created higher number is respected)."""
    n = 0
    if COUNTER.exists():
        try:
            n = int(COUNTER.read_text().strip())
        except ValueError:
            n = 0
    for p in TMP.glob("entry_run*.txt"):
        m = re.match(r"entry_run(\d+)\.txt$", p.name)
        if m:
            n = max(n, int(m.group(1)))
    COUNTER.write_text(f"{n + 1}\n")
    return TMP / f"entry_run{n + 1}.txt"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--seconds", type=int, default=None,
                    help="cut the run after this many seconds (default: no cap; the agent "
                         "passes it explicitly)")
    ap.add_argument("--max-log", type=int, default=200, metavar="MB",
                    help="when there is no --seconds, kill the run once the log passes "
                         "this many MB (0 = no guard)")
    ap.add_argument("--tail", type=int, default=15)
    ap.add_argument("--inherit-env", action="store_true",
                    help="keep the shell's ITSDEMO_* variables (dropping them is the default)")
    ap.add_argument("--clear-env", action="store_true",
                    help="accepted for compatibility; dropping ITSDEMO_* is the default")
    ap.add_argument("--env", action="append", default=[], metavar="NAME=VALUE",
                    help="set a variable for the child (repeatable)")
    ap.add_argument("--menu", action="store_true",
                    help="ITSDEMO_MENU=1: inject Enter at the menu instead of waiting for keys")
    ap.add_argument("--headless", action="store_true",
                    help="ITSDEMO_PRESENT=0: no window (the window is the default)")
    ap.add_argument("--wav", action="store_true",
                    help="ITSDEMO_WAV=1: tee the audio to tmp\\audio_halt.wav")
    ap.add_argument("--trace", nargs="?", type=int, const=400000, default=None, metavar="N",
                    help="ITSDEMO_TBUDGET=N: allow N TEMP trace lines (default N=400000)")
    ap.add_argument("guest", nargs="*")
    a = ap.parse_args()
    guest = a.guest or ["data\\bin\\unpacked_image.bin", "data\\megafile\\"]

    if not EXE.exists():
        print(f"missing {EXE} - run: python develop/analysis/build_itsdemo_win.py")
        return 2
    pids = leftover_pids()
    if pids:
        print("leftover itsdemo_win.exe PID(s): " + ", ".join(pids))
        print("stop them first: Stop-Process -Id <PID>")
        return 2

    # An interactive shell keeps ITSDEMO_* from an earlier experiment and that
    # changes the run silently: run 7915 inherited ITSDEMO_RETRACE=0, so the
    # retrace seam wait was off, g.Frames dropped to 1 and the presenter ran at
    # 120-1875 fps, which moves the Director sequences and the camera. So the
    # variables are dropped unless --inherit-env says otherwise.
    if not a.inherit_env:
        dropped = sorted(k for k in os.environ if k.startswith("ITSDEMO_"))
        for k in dropped:
            del os.environ[k]
        if dropped:
            print("dropped " + " ".join(dropped))
    for on, name, value in ((a.menu, "ITSDEMO_MENU", "1"),
                            (a.headless, "ITSDEMO_PRESENT", "0"),
                            (a.wav, "ITSDEMO_WAV", "1")):
        if on:
            os.environ[name] = value
    if a.trace is not None:
        os.environ["ITSDEMO_TBUDGET"] = str(a.trace)
    for kv in a.env:
        k, _, v = kv.partition("=")
        os.environ[k] = v
    its = {k: os.environ[k] for k in os.environ if k.startswith("ITSDEMO_")}
    print("env " + (" ".join(f"{k}={its[k]}" for k in sorted(its)) if its
                    else "(no ITSDEMO_* set)"))
    TMP.mkdir(exist_ok=True)
    log = next_log()
    with open(log, "wb") as fh:
        proc = subprocess.Popen([str(EXE)] + guest, cwd=ROOT, stdout=fh, stderr=subprocess.STDOUT)
        cut = None
        if a.seconds is not None:
            try:
                rc = proc.wait(timeout=a.seconds)
            except subprocess.TimeoutExpired:
                proc.kill()
                rc = proc.wait()
                cut = f"CUT at {a.seconds}s"
        else:
            # No cap: the host ends the run (one pass ends at Halt(0), Loop runs until
            # the window closes). The guard against an infinite loop is the log size,
            # because an endless loop is exactly what grows a huge log.
            limit = max(0, a.max_log) * 1024 * 1024
            while proc.poll() is None:
                time.sleep(1.0)
                try:
                    size = log.stat().st_size
                except OSError:
                    size = 0
                if limit and size > limit:
                    proc.kill()
                    cut = f"CUT: log passed {a.max_log} MB"
                    break
            rc = proc.wait()

    lines = log.read_text(encoding="utf-8", errors="replace").splitlines()
    mb = log.stat().st_size / (1024 * 1024)
    print(f"log {log.name}  lines {len(lines)}  {mb:.1f} MB  rc {rc}" + (f"  {cut}" if cut else ""))
    for m in MARKERS:
        c = sum(1 for ln in lines if m in ln)
        if c:
            print(f"  {m}: {c}")
    print("--- tail ---")
    for ln in lines[-a.tail:]:
        print(ln)
    return 0


if __name__ == "__main__":
    sys.exit(main())
