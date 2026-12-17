# m68k software floating point

The m68k shared libraries build the `float`, `double` and `floatex` objects from the same GCC 16.2.0 assembly as the ptOS 1.0.3 SDK. The SDK archive contains absolute references to its exception state. Building these objects with `-fPIC` keeps ELF text read-only on machines with or without a hardware FPU. The final library link still enforces `-z text`.

The files in `m68k` are verbatim from `libgcc/config/m68k` after applying the SDK’s `patches/gcc-16.2.0-ptos.patch`. Both source files retain their original licenses. [GCC 16.2.0](https://gcc.gnu.org/git/?p=gcc.git;a=tree;f=libgcc/config/m68k;hb=refs/tags/releases/gcc-16.2.0) · [ptOS SDK source](https://github.com/kelihlodversson/pTOS-toolchain/tree/ae2fc7f3e51ed44ee299d70b78adf10199d1f6fd)
