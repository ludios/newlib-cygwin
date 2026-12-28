# Compiler flags and speed

Better compiler flags don't make the DLL faster. Locked instructions on the way into the DLL do cost time, and some of them can go. Measured on 2026-12-28 with da605792c9ef, in a quiet copy of the winvm VM (Windows 11, on a Ryzen 9 9955HX, which is Zen 5), not on Windows 10. Nothing of this is in the DLL.

## Flags

- Compared with `-O2` (the default): `-O3`; `-O2 -march=x86-64-v3 -mtune=znver4`; `-O3 -march=znver5`. In 15 workloads (loops, fork, exec and pipes in bash, find, ls -lR, git, grep, sort, sed, awk; 7 interleaved runs), the medians were within about 2% of those of the official 3.6.12 DLL, which is as much as `-O2` differed from it. The exception is a loop with bash's `read` on a pipe, whose times varied by 10% with every DLL.
- mintty (6 MB of ASCII, 4 MB of coloured text, until it answers `CSI c`; 10 runs): 335 and 124 ms with `-O2`, 331 and 123 with `-O3`, but 356 and 131 with `-march=znver5`. Differences of up to 3% also come from code that merely moved.
- The reason: with fork and exec, only 0.4% of the samples are in `cygwin1.dll`, with find and git status 3 to 4%. The rest is mostly the Windows kernel.
- `-march` with AVX needs `-Wa,-muse-unaligned-vector-move`, or it can crash (GCC bug 54412, see mintty's notes on rendering performance). Signal handlers are no problem, as `sigdelayed` uses `xsave`.
- LTO doesn't link: `mm/malloc_wrapper.cc` declares `_sigbe` as a function, another file as a variable. Not pursued, for the reason above.

## What does help

Medians relative to the DLL without these changes, 9 to 15 interleaved runs:

| | bash loop without fork | awk | sed | `LC_ALL=C sort` |
|---|---|---|---|---|
| 1. `_sigfe` | 0.93 | 0.96 | 0.98 | 1.0 |
| 1 and 2. malloc's lock | 0.81 | 0.92 | 0.94 | 1.0 |
| 1, 2 and 3. `memcmp()` | 0.81 | 0.91 | 0.93 | 0.97 |

They make no difference for fork, exec and git, and none in mintty that stands out from the 3% above. All checks of `test-pty` passed with 1, and with 1 and 2.

1. Nearly each call into the DLL goes through `_sigfe` and `_sigbe` (`scripts/gendef`), which have three locked instructions, at about 20 cycles each. `xchgq %r11,8(%rsp)` in `_sigfe` doesn't need to be one (`xchg` with memory always locks): the thread holds `stacklock` there. Use two `movq` instead, and put `.balign 64` before both functions. Without the alignment, sed got 5% slower, because `_sigbe` had moved.
2. `malloc()` and `free()` take an SRW lock, which needs two locked instructions. A lock that is taken with `xchg` and released with a plain store needs one. The prototype called `Sleep()` if the lock was taken for long, which can cost a timer tick; a real one should wait with `RtlWaitOnAddress()` and a timeout, as a plain store can miss a waiter.
3. newlib's `memcmp()`, `strcmp()` and `strcpy()` go byte by byte if the pointers aren't both aligned to 8: 200 to 250 ns per 1000 bytes. The prototype compared 16 bytes at a time with SSE2. `memcpy()` of 24 to 100 bytes takes 12 ns because of `rep movs`. Neither shows up in the profiles, except `memcmp()` in sort.

Also, in the VM, Defender's real-time protection made fork and exec take 14% longer, `git status` 8%, and `grep -r` 20%, compared with an exclusion for `C:\cygwin64`.

## How to measure

- Sample the guest from the host with `perf kvm --guest record -e cycles:G -p QEMU_PID`, and tell the DLL's functions by its base address in `/proc/self/maps`, which can change each time the DLL is loaded again. Locked instructions get too many samples, because the interrupt waits for them. So trust A/B runs, not percentages.
- A fresh VM is busy for a long time with Defender and updates. Put `restrict=on` into QEMU's `-netdev user`, and check with `perf stat -e cycles:G` that the VM is idle.
- Build variants by configuring with `CFLAGS_FOR_TARGET` and `CXXFLAGS_FOR_TARGET`, and `-Wno-error`.
