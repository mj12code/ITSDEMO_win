NASM 3.02 win64 ndisasm.exe is fetched by develop/analysis/prepare.py.

Upstream: https://www.nasm.us/pub/nasm/releasebuilds/3.02/win64/nasm-3.02-win64.zip
SHA-256: 161d0bfaff53c2f9e9f3e69fd0672323ebabafd1268976a5cec11be92a19aee7
License: BSD-2-Clause (LICENSE from the zip is extracted next to ndisasm.exe).

The binary is gitignored. Search order used by disasm_range.py:
  1. NDISASM environment variable
  2. tools/nasm/ndisasm.exe
  3. PATH
