# Known bugs in winsup

On 2027-01-01, 97 agents (Opus 5.6) looked for bugs in the 97 most suspicious of the 642 C and C++ files in `winsup/`, one agent per file, at 235c9b06c8e2. **They reported 1120 bugs that are listed here, and none is fixed in the fork yet.** All come from upstream, which has fixed 5 of them since; the agents found no new ones in the fork's own changes to these files. The other 545 files only got a quick look, so there are more bugs. Among them are some that the fork changes a lot: select.cc, poll.cc, timerfd.cc, fork.cc, tty.cc, fhandler/termios.cc and fhandler/fifo.cc.

What is right is what Linux does, unless Cygwin's documentation says that something is different on purpose. For what Linux doesn't have, the documentation decides.

## The lists

The number after a file is that of its bugs. If a bug was found in several files, only one of them has it, and the others point to it.

- [Terminals](Known%20bugs%20in%20winsup/Terminals.md): console.cc 25, pty.cc 39
- [Signals and processes](Known%20bugs%20in%20winsup/Signals%20and%20processes.md): exceptions.cc 29, signal.cc 25, sigproc.cc 20, pinfo.cc 10, spawn.cc 19, dcrt0.cc 15, posix_timer.cc 15, sched.cc 6
- [Threads, semaphores, message queues and AIO](Known%20bugs%20in%20winsup/Threads%2C%20semaphores%2C%20message%20queues%20and%20AIO.md): thread.cc 36, mtx.c 2, posix_ipc.cc 9, mqueue.cc 18, aio.cc 19
- [Files and paths](Known%20bugs%20in%20winsup/Files%20and%20paths.md): syscalls.cc 29, path.cc 29, mount.cc 19, base.cc 18, disk_file.cc 26, pipe.cc 15, dtable.cc 12, flock.cc 16, ntea.cc 9, quotactl.cc 5
- [Directories that Cygwin makes up](Known%20bugs%20in%20winsup/Directories%20that%20Cygwin%20makes%20up.md): virtual.cc 13, proc.cc 12, process.cc 13, procsys.cc 14, registry.cc 17, dev.cc 6, dev_disk.cc 8, netdrive.cc 9
- [Permissions and users](Known%20bugs%20in%20winsup/Permissions%20and%20users.md): acl.cc 14, posixacl.cc 13, base.cc 7, uinfo.cc 12
- [Sockets and network](Known%20bugs%20in%20winsup/Sockets%20and%20network.md): socket_inet.cc 31, socket_local.cc 15, net.cc 17, netdb.cc 4, minires.c 14, minires-os-if.c 10, inet_network.c 3, rexec.cc 5, syslog.cc 11
- [Memory and DLLs](Known%20bugs%20in%20winsup/Memory%20and%20DLLs.md): mmap.cc 23, dll_init.cc 11, dlfcn.cc 12
- [Strings, locales and mathematics](Known%20bugs%20in%20winsup/Strings%2C%20locales%20and%20mathematics.md): strfuncs.cc 15, nlsfuncs.cc 17, regcomp.c 11, engine.c 12, glob.cc 16, glob_pattern_p.cc 2, fnmatch.c 7, strptime.cc 9, strfmon.c 10, powl.c 4, expm1l.c 3, acoshl.c 3
- [Sound and serial ports](Known%20bugs%20in%20winsup/Sound%20and%20serial%20ports.md): dsp.cc 18, mixer.cc 6, serial.cc 19
- [Other functions](Known%20bugs%20in%20winsup/Other%20functions.md): bsdlib.cc 12, assert.cc 4, sysconf.cc 4
- [cygserver](Known%20bugs%20in%20winsup/cygserver.md): process.cc 1, sysv_msg.cc 11, sysv_sem.cc 5, shm.cc 6
- [Utilities](Known%20bugs%20in%20winsup/Utilities.md): cygcheck.cc 25, strace.cc 22, ssp.c 14, path.cc 15, mount.cc 9, umount.cc 2, regtool.cc 17, setfacl.c 11, getconf.c 6, gencat.c 10, newgrp.c 8, chattr.c 5, lsattr.c 4, bloda.cc 2
- [Tests](Known%20bugs%20in%20winsup/Tests.md): symlink01.c 5, rename01.c 3, getpgid01.c 1, pipe10.c 1, getppid02.c 0, execl01.c 1, execle01.c 0, execlp01.c 0, execv01.c 0, execve01.c 1, execvp01.c 0, write_log.c 4

An entry looks like `- LINE (severity): what goes wrong. Fix: an idea. [PROGRAM]`. The fixes that somebody tried in a changed DLL say so, e.g. with "(Tried.)". The others are only ideas. Each agent chose the severities for its own file, so they aren't comparable between files.

63 more bugs might let somebody attack others: another user, a server or client on the network, or a DNS server. They are in `ai-notes/Security bugs in winsup.md`, only on the machine where the agents ran, because this repository is public and nobody has told Cygwin yet.

## How sure this is

- All but 14 of the 1120 bugs have a program or script that showed the bug on Windows 11 with the DLL and utilities of 235c9b06c8e2. After the agents, all of these ran a second time, and showed it again. Some races need several runs, or a busy VM, such as flock.cc:1110 and dll_init.cc's native_threads.c.
- The other 14 say that they only showed with a changed DLL or a copy of the code on Linux, or were only read.
- The programs in C also ran on Linux. 674 print `ok` there, and 231 use Windows functions and can't be compiled. The other 105 need something that the sandbox lacked, such as root, a network or a locale. None of them contradicts an entry.
- 84 more reports were about bugs that another agent found, too, on its own.
- Nobody has read every entry critically, so a severity, a cause or a fix may be wrong. Reviewers already found a few fixes that would do harm, and these are corrected, but there may be more. Run the program before you fix something.

## The programs and the details

`~/.cache/winsup-bugs` on xclank isn't in the repository. `all-bugs.md` has the cause, an example, the command and its output for each bug, and what the agents checked and found to be right. To find a bug there, search for the name of its program. `BRIEF.md` explains the tools: `./xrun signal work/signal/PROGRAM.c` compiles a program and runs it on Windows in about 4 s, `xdll` tries out a changed DLL, and `rerun.py` runs all programs again in 7 minutes.

These need the VM `winvm-bugs` (`~/vm/winvm-bugs/code/w start`) and the Docker container `winsup-bugs` (`docker start winsup-bugs`), both on aclank.

## Worth fixing first

Lost or wrong data:

- mmap.cc:482: `mmap()` reuses pages without clearing them, so `calloc()` returns old data.
- disk_file.cc:1326 and 1328: `posix_fallocate()` writes zeros into the data of sparse files.
- disk_file.cc:1707: after `exec()`, `pread()` and `pwrite()` can use another file.
- posix_ipc.cc:506: after `sem_open()`, `exit()` can overwrite the first 24 bytes of an unrelated file.
- pipe.cc:634: `write()` to a pipe says that it wrote less than the reader got, if a signal arrives.
- base.cc:200: `read()` of exactly 4 GB returns 0, which looks like the end of the file.
- aio.cc:315: `aio_write()` with O_APPEND overwrites the beginning of the file.

Signals and processes:

- sigproc.cc:1640: a signal to a process that is in `exec()` gets lost, even SIGKILL.
- sigproc.cc:1648: a blocked signal with an SA_SIGINFO handler holds back all others.
- sigproc.cc:1629: signals stay blocked in a child if one arrives during `fork()`. Only needs `deltamask = 0` in cygtls.cc.
- sigproc.cc:288: `waitpid (-PGID, ...)` always fails.
- pinfo.cc:1286: `si_status` of SIGCHLD is wrong.
- signal.cc:712 and 631: `sigwait()` makes a process immune to SIGKILL.
- flock.cc:1356 and 377: waiters hang if the owner of a lock dies, and `system()` releases the caller's `fcntl()` locks.
- thread.cc:2151: `fork()` hangs while another thread waits in `getchar()`.
- dcrt0.cc:319: `\"` in the arguments from Windows programs such as Python and Node is misunderstood.

Terminals:

- pty.cc:2911, 4920 and 1582, console.cc:163: a large paste, a key at the end of a Windows program, Ctrl+C in dash, or `cat` of a file with ESC NUL crash or block the terminal.
- console.cc:1341: programs miss changes of the window's size.

Text and numbers:

- nlsfuncs.cc:293: `sort` gives up if a line isn't valid UTF-8.
- regcomp.c:1611 and 840: `[éa]` doesn't match "é", and basic regexes refuse "č".
- expm1l.c: `expm1l()` is wrong for 0 < |x| < 0.69, because of a typo, `_x86_64__`. `powl.c`: in threads, `long double` is only as precise as `double`.
- dlfcn.cc:331: `dlsym (RTLD_DEFAULT, "strtol")` finds the one of Windows, with a 32-bit `long`.

Utilities: strace.cc:243 drops the double quotes in arguments.

## Opportunities to simplify

- aio.cc is wrong in nearly everything that it does (19 bugs). Writing it anew may be easier than fixing it.
- socket_inet.cc and socket_local.cc contain the same code for `accept()`, sending and receiving, so more than 10 bugs are in both. It could move into `fhandler_socket_wsock`.
- The directories that Cygwin makes up share bugs because each has its own copy of a check. `flags & O_WRONLY`, which misses O_RDWR, is in 9 files.
- `winsup/utils/path.cc` has its own parser of `/etc/fstab`, which differs from that in mount.cc in many ways. `utils/profiler.cc` began as a copy of strace.cc, and both start programs in the same wrong way.
- `ssp` ends every Cygwin program while it starts. If nobody misses it, it could go.
- Nothing uses `testsuite/libltp/lib/write_log.c`. The tests `execl01`, `execle01`, `execlp01`, `execv01`, `execve01`, `execvp01`, `getpgid01`, `getppid02` and `pipe10` pass even if the function that they test is broken.

## Already fixed upstream

In `main` at c49a076dbcae:

- exceptions.cc:1038 (STATUS_SINGLE_STEP, but not the one about gdb) and 1063: 1dfe9f03d4b5, 8572af96b79c, 10abd229e341, 6820ea1032db, 1c1a31a470b0.
- dcrt0.cc:811: 423660251588. pty.cc:5113: c49a076dbcae. console.cc:4636: 546f66374458.

## Found by the way

- `newlib/libc/include/math.h`:582 and 585 declare `exp10l()` and `pow10l()` with `float` instead of `long double`, so `exp10l()` crashes.
- `newlib/libc/locale/locale.c`:709 tests `val > 10` instead of `val >= 10`, so ISO-8859-10 becomes "ISO-8859-0".
- mm/malloc_wrapper.cc:183: `posix_memalign()` accepts the alignments 0, 1, 2 and 4, where Linux fails with EINVAL. Only read.
- mm/cygheap.cc:116: blocks of up to 32 bytes have bucket number 0, which looks like a null `ptr`, so they aren't freed after `exec()`. Only read.
- mm/heap.cc:138: if the heap has grown beyond its first 512 MB, a forked child reserves more than `max` says, so its next `sbrk()` beyond `max` fails. `malloc()` then uses `mmap()`. Only read.
- net.cc:225: `find_winsock_errno()` lacks a `return` before `geterrno_from_win_error()`. No call was found that shows it.
- After Windows has ended a program with 0xC0000409, bash sees the exit status 0 (`work/fhandler-mixer/ff.c`). Nobody has looked for the cause.
