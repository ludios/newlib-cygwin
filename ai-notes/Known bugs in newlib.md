# Known bugs in newlib

At the end of 2026, agents looked for bugs in the 41 most suspicious files of newlib's C library and math functions that are in `cygwin1.dll`. They found 184, 180 of them on Cygwin, and nearly all are fixed since 07b4d9d9acdb. The rule was: do what glibc 2.44 does, even if POSIX says something else. The other files got only a quick look, so there are more bugs.

Each fixed function has its tests in `prime/tests/`: argz.c, complex.c, dbm.c, ecvt.c, libc.c, libm.c, popen.c, printf.c, scanf.c, streams.c, strftime.c, strtod.c, wordexp.c, wscanf.c, xdr.c.

## Left as they are, because glibc does the same

- `strftime ("%P")` damages double-byte characters in SJIS and Big5, and `strftime()` doesn't set ERANGE if the result doesn't fit.
- `setvbuf()` in a write callback of `fopencookie()` makes `fflush()` write freed memory.
- `getline()` returns a partial line after a read error.
- `fflush (NULL)` doesn't update the size of `open_memstream()`.
- `xdrrec_setpos()` and `__xdrrec_getrec()` have several faults, which glibc's xdr_rec.c had, too, until 2.31 dropped it.

## Left, because a fix is hard or not worth it

- `fflush (NULL)` can hang forever while other threads open and close files, also with the official DLL. `pthread_mutex_lock()` reads the pointer to the mutex of a `FILE`, then `fclose()` destroys that mutex. A fix needs locks that live as long as the slot in the list of streams, as in FreeBSD. But then a program that closes a stream which it has locked with `flockfile()` blocks the next user of the slot. Don't let `_fflush_r()` look at `_flags` again once it has the lock instead: programs with threads crashed or hung within seconds then, because now the slot gets reused.
- `fflush (NULL)` and `exit()` only flush streams without a descriptor if the calling thread has opened them. In the child of `fork()`, the stacks of other threads don't exist, and the cookie or the buffer of `fmemopen()` may be there.
- `strtof()`, `wcstof()` and `scanf ("%f")` round twice, first to double. Only seen with numbers made for it, e.g. 1.0000000596046447753906251.
- `strtod()`, `strtof()` and their wide versions ignore `fesetround()`. `strtold()` doesn't.
- `strtof()` sets ERANGE for exact subnormal numbers, and `strtod()` for exact ones in decimal.
- dbm: if reading, writing or `malloc()` fails while a bucket with overflow pages is split, or if the database is completely full then, records of that bucket get lost. If `dbm_store()` fails while it replaces a value, the old one can be gone. Only the header of a file is checked, so other damage can still lead to reads out of bounds.
- `printf()` knows only 9 numbered arguments (NL_ARGMAX), and `%Ld` isn't `%lld`.
- `wordexp()`: a syntax error within `$(...)` gives 0 and no word, and `${unset:-word}` is allowed with WRDE_UNDEF.
- `strftime()` doesn't know glibc's flags `-`, `_`, `^` and `#`, e.g. `%-d`.
- `scanf()` doesn't read `nan(...)`. In GB18030, `ungetwc()` of the first half of a surrogate pair fails.
- `clog()` is inaccurate if |z| is close to 1, and for subnormal numbers. FreeBSD's s_clog.c would fix that. `tanl()` is wrong for huge angles.
- `stdlib.h` doesn't declare `ecvt()`, `fcvt()` and `gcvt()` with `_GNU_SOURCE`, as glibc does.

## Fixes that need more than a new DLL

These are in header files, so programs only get them if the headers get installed and the programs compiled again:

- `envz.h` lacked `extern "C"`, so C++ programs couldn't be linked.
- `putc()` in a text stream ignored an error of the `\r` (stdio.h).

## Ideas

- `sqrt()` works bit by bit and takes about 160 ns. With a version that uses `sqrtsd` in `newlib/libm/machine/x86_64`, as aarch64 has one, `casin()` was 10 times as fast, and `hypot()`, `asin()`, `pow()` etc. call it, too.
- `_dcvt()` and `print_f()` in ecvtbuf.c are used by nothing and could be deleted.
