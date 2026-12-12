# Building the code mods

Both mods are plain C with no C runtime (freestanding), built with clang + lld for x86-64 Windows (LLVM 18 used).
They can be built on Windows or Linux.

```sh
# in src/realistic_soil (or src/any_excavator: use anyx.c and any_excavator.dll)
llvm-dlltool -m i386:x86-64 -d k32.def -l kernel32.lib
llvm-rc -no-preprocess -fo version.res version.rc
clang -target x86_64-pc-windows-msvc -O2 -ffreestanding -fno-stack-protector -fno-builtin -mno-stack-arg-probe -c realistic_soil.c -o mod.obj
lld-link /dll /entry:DllMain /nodefaultlib /subsystem:windows /Brepro mod.obj version.res kernel32.lib /out:realistic_soil.dll
```

`/Brepro` makes the build reproducible: with the same LLVM version the result is byte-for-byte identical to the DLLs in
`mods/`, so anyone can check that the published DLLs come from this source (compare SHA-256 hashes).

Notes:
- `version.rc` gives the DLL its file details (product, author, description, version) shown in Windows' file properties.
- `-mno-stack-arg-probe` means no `__chkstk`: keep every function's stack frame under 4 KB (big buffers are static or
  come from `VirtualAlloc`).
- `modloader_core.h` is the Dirt Town Mod Loader's SDK header (`sdk/modloader.h` in the loader's download).
- The mods only use the loader's API (events, settings, log, keys). The memory offsets they read are for game build
  `5c25db8fe242` and are written next to each use in the source; both mods switch themselves off on any other build
  (realistic_soil's dirt part also knows `9b728dc85f75` and `6567e33bb70c`).
- `any_excavator/gen_core.h` (the Realistic-copy translator) has no Windows code and can be tested on any OS with gcc.
