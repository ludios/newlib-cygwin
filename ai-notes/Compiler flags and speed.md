# Compiler flags and speed

Better compiler flags don't make the DLL faster. Locked instructions on the way into the DLL do cost time, and some of them can go. Measured on 2026-12-28 with da605792c9ef, in a quiet copy of the winvm VM (Windows 11, on a Ryzen 9 9955HX, which is Zen 5), not on Windows 10. Nothing of this is in the DLL.

## Flags

- Medians relative to `-O2`, the default, in 14 workloads (loops, fork, exec and pipes in bash, find, ls -lR, git, grep, sort, sed, awk; 7 interleaved runs): `-O3` 0.96 to 1.02, `-O2 -march=x86-64-v3 -mtune=znver4` 0.96 to 1.00, `-O3 -march=znver5` 0.96 to 1.01, the official 3.6.12 DLL 0.96 to 1.01. The 0.96 is from find and `grep -r`, where all other DLLs were equally fast: `-O2` always ran first, probably with colder caches. Left out: a loop with bash's `read` on a pipe, whose times varied by 10% with every DLL.
- mintty (6 MB of ASCII, 4 MB of coloured text, until it answers `CSI c`; 10 runs): 335 and 124 ms with `-O2`, 331 and 123 with `-O3`, but 356 and 131 with `-O3 -march=znver5`. The x86-64-v3 build didn't run in mintty. Differences of up to 3% also come from code that merely moved.
- The reasons: with fork and exec, only 0.4% of the samples are in `cygwin1.dll`, with find and git status 3 to 4%; the rest is mostly the Windows kernel. In loops without fork, the DLL does take much of the time, but in the assembly of `scripts/gendef` and in the lock of `malloc()`, which is in ntdll. Flags change neither.
- `-march` with AVX needs `-Wa,-muse-unaligned-vector-move`, or it can crash (GCC bug 54412, see `~/code/system/mintty/ai-notes/Rendering performance.md`). Code that a signal interrupts keeps its AVX registers, as `sigdelayed` uses `xsave`. But for handlers with SA_ONSTACK, the inline assembly in `call_signal_handler()` doesn't tell GCC that the handler can change rax and the vector registers. That is a bug with any flags; whether GCC keeps something in them there wasn't checked.
- LTO doesn't link: `mm/malloc_wrapper.cc` declares `_sigbe` as a function, another file as a variable. Not pursued, for the reason above.

## What does help

Medians relative to the DLL without these changes, 9 to 15 interleaved runs:

| | bash loop without fork | awk | sed | `LC_ALL=C sort` |
|---|---|---|---|---|
| 1. `_sigfe` | 0.93 | 0.96 | 0.98 | 1.0 |
| 1 and 2. malloc's lock | 0.81 | 0.92 | 0.94 | 1.0 |
| 1, 2 and 3. `memcmp()` | 0.81 | 0.91 | 0.93 | 0.97 |

`.balign 64` alone (see 1) gave 1.00, 1.00 and 1.01 in the first three, so the gain is from the removed lock. Sed with 1, and sort with 3, are within what moved code can cause. The loop is `for ((i=0;i<600000;i++)); do x=${i/1/2}; y="$x$i"; done`; the others process a file of 400,000 lines (23 MB). The loop, awk and sed have a single thread.

1 made no difference for fork, exec and `git status` (2 and 3 weren't tried there), none of the three did for `git log -p`, and none in mintty stood out from the 3% above. All checks of `test-pty` passed with 1, and with 1 and 2.

1. System calls, stdio, `malloc()` and `free()` go through `_sigfe` and `_sigbe` (`scripts/gendef`); functions marked NOSIGFE in `cygwin.din`, such as `strlen()` and `memcmp()`, don't. The two have three locked instructions, at about 20 cycles each. `xchgq %r11,8(%rsp)` in `_sigfe` doesn't need to be one (`xchg` with memory always locks): the thread holds `stacklock` there. No register is free for a swap, so replace the `leaq`, `xchgq` and `movq` by `movq 8(%rsp),%r11`; `movq %r11,(%rax)`; `leaq _sigbe(%rip),%r11`; `movq %r11,8(%rsp)`, in this order. Put `.balign 64` before both functions: without it, sed got 5% slower, because `_sigbe` had moved.
2. `malloc()` and `free()` take an SRW lock, which needs two locked instructions. A lock that is taken with `xchg` and released with a plain store needs one. The prototype called `Sleep()` if the lock was taken for long, which can cost a timer tick; a real one should wait with `RtlWaitOnAddress()`. It needs a timeout, too, as a plain store can miss a waiter, which then waits for up to a tick although the lock is free. So measure programs with several threads that allocate before replacing the SRW lock. So far, there is only a loop of `malloc()` and `free()` in 4 threads, which took 256 instead of 346 ns per pair at best, but varied a lot.
3. newlib's `memcmp()`, `strcmp()` and `strcpy()` go byte by byte if the pointers aren't both aligned to 8: 200 to 250 ns per 1000 bytes. The prototype compared 16 bytes at a time with SSE2. Simpler, but not tried: `_HAVE_HW_MISALIGNED_ACCESS` in newlib makes them compare 8 bytes at a time. Use either only for `memcmp()`: the other two would read beyond the end of the string, which crashes at the end of a mapped page, unless they check for that. `memcpy()` of 24 to 100 bytes takes 12 ns because of `rep movs`. Neither shows up in the profiles, except `memcmp()` in sort.

Also, in the VM, Defender's real-time protection made fork and exec take 14% longer, `git status` 8%, and `grep -r` 20%, compared with an exclusion for `C:\cygwin64`.

## How to measure

- Sample the guest from its host, aclank, with `perf kvm --guest record -e cycles:G -p QEMU_PID`, and tell the DLL's functions by its base address in `/proc/self/maps`, which can change each time the DLL is loaded again. Locked instructions get too many samples, because the interrupt waits for them. So trust A/B runs, not percentages.
- A fresh VM is busy for a long time with Defender and updates. Put `restrict=on` into QEMU's `-netdev user`, and check with `perf stat -e cycles:G` on aclank that the VM is idle.
- Build variants by configuring with `CFLAGS_FOR_TARGET` and `CXXFLAGS_FOR_TARGET`, and `-Wno-error`, each in a build directory of its own. `./build-dll` doesn't pass these variables into the container, and doesn't configure again if its build directory exists.
