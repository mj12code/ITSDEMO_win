#!/usr/bin/env python3
"""Rewrite lifted/itsdemo_lifted.vcxproj.filters from the project file.

Source Files holds Runtime, Named, nosym, and one folder per .32 module.
Header Files holds Runtime and the matching .32 headers.
"""

from __future__ import annotations

import re
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PROJ = ROOT / "lifted" / "itsdemo_lifted.vcxproj"
FILTERS = ROOT / "lifted" / "itsdemo_lifted.vcxproj.filters"

NS = uuid.UUID("c3a91e40-7b2d-4f18-9a6e-2d5c8b71e0f3")

TOP = (
    (
        "Source Files",
        "{4FC737F1-C7A5-4376-A066-2A32D752A2FF}",
        "cpp;c;cc;cxx;c++;cppm;ixx;def;odl;idl;hpj;bat;asm;asmx",
    ),
    (
        "Header Files",
        "{93995380-89BD-4b04-88EB-625FBE52EBFB}",
        "h;hh;hpp;hxx;h++;hm;inl;inc;ipp;xsd",
    ),
    (
        "Resource Files",
        "{67DA6AB6-F800-4c08-8B7A-83BB121AAD01}",
        "rc;ico;cur;bmp;dlg;rc2;rct;bin;rgs;gif;jpg;jpeg;jpe;resx;tiff;tif;png;wav;mfcribbon-ms",
    ),
)

RUNTIME_CPP = {
    "global.cpp",
    "runtime.cpp",
    "far_targets.cpp",
    "far32_targets.cpp",
    "temp_dump.cpp",
}
RUNTIME_H = {"calls.h", "global.h", "platform.h", "runtime.h"}
MODULES = ("VRVECLIN", "SND_MASM", "VRSPR320", "VRFLR320", "WALL_320")
HEADER_MODULE = {
    "vrveclin.h": "VRVECLIN",
    "snd_masm.h": "SND_MASM",
    "vrspr320.h": "VRSPR320",
    "vrflr320.h": "VRFLR320",
    "wall_320.h": "WALL_320",
}

COMPILE_RE = re.compile(r'<ClCompile Include="([^"]+)"')
INCLUDE_RE = re.compile(r'<ClInclude Include="([^"]+)"')


def guid_for(name: str) -> str:
    return "{" + str(uuid.uuid5(NS, name)).upper() + "}"


def source_filter(name: str) -> str:
    if name in RUNTIME_CPP or name.startswith("dyn_far_"):
        return r"Source Files\Runtime"
    if name.startswith("nosym_"):
        return r"Source Files\nosym"
    for module in MODULES:
        if name.startswith(module + "_"):
            return rf"Source Files\{module}"
    return r"Source Files\Named"


def header_filter(name: str) -> str:
    if name in RUNTIME_H:
        return r"Header Files\Runtime"
    module = HEADER_MODULE.get(name.lower())
    if module:
        return rf"Header Files\{module}"
    return "Header Files"


def write_lifted_filters(proj: Path | None = None, dest: Path | None = None) -> Path:
    proj = proj or PROJ
    dest = dest or FILTERS
    text = proj.read_text(encoding="utf-8")
    sources = COMPILE_RE.findall(text)
    headers = INCLUDE_RE.findall(text)

    used = []
    source_items = []
    for name in sources:
        folder = source_filter(name)
        if folder not in used:
            used.append(folder)
        source_items.append((name, folder))
    header_items = []
    for name in headers:
        folder = header_filter(name)
        if folder not in used:
            used.append(folder)
        header_items.append((name, folder))

    lines = [
        '<?xml version="1.0" encoding="utf-8"?>',
        '<Project ToolsVersion="4.0" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">',
        "  <ItemGroup>",
    ]
    for name, ident, extensions in TOP:
        lines.append(f'    <Filter Include="{name}">')
        lines.append(f"      <UniqueIdentifier>{ident}</UniqueIdentifier>")
        lines.append(f"      <Extensions>{extensions}</Extensions>")
        lines.append("    </Filter>")
    for name in used:
        lines.append(f'    <Filter Include="{name}">')
        lines.append(f"      <UniqueIdentifier>{guid_for(name)}</UniqueIdentifier>")
        lines.append("    </Filter>")
    lines.append("  </ItemGroup>")
    if source_items:
        lines.append("  <ItemGroup>")
        for name, folder in source_items:
            lines.append(f'    <ClCompile Include="{name}">')
            lines.append(f"      <Filter>{folder}</Filter>")
            lines.append("    </ClCompile>")
        lines.append("  </ItemGroup>")
    if header_items:
        lines.append("  <ItemGroup>")
        for name, folder in header_items:
            lines.append(f'    <ClInclude Include="{name}">')
            lines.append(f"      <Filter>{folder}</Filter>")
            lines.append("    </ClInclude>")
        lines.append("  </ItemGroup>")
    lines.append("</Project>")
    lines.append("")
    dest.write_bytes(("\r\n".join(lines)).encode("utf-8-sig"))
    return dest


def main() -> None:
    path = write_lifted_filters()
    print(path)


if __name__ == "__main__":
    main()
