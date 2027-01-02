# Known bugs in winsup

On 2027-01-01, 97 agents (Opus 5.6) looked for bugs in the 97 most suspicious of the 642 C and C++ files in `winsup/`, one agent per file, at 235c9b06c8e2. They found 1183, among them 63 that let somebody attack others. **The fork has fixed 218 of them since: all of these 63, and the worst of the others. The lists have the other 965.** All come from upstream; the agents found no new ones in the fork's own changes to these files. The other 545 files only got a quick look, so there are more bugs. Among them are some that the fork changes a lot: select.cc, poll.cc, timerfd.cc, fork.cc, tty.cc, fhandler/termios.cc and fhandler/fifo.cc.

What is right is what Linux does, unless Cygwin's documentation says that something is different on purpose. For what Linux doesn't have, the documentation decides.

## The lists

The number after a file is that of its bugs. If a bug was found in several files, only one of them has it, and the others point to it.

- [Terminals](Known%20bugs%20in%20winsup/Terminals.md): console.cc 20, pty.cc 29
- [Signals and processes](Known%20bugs%20in%20winsup/Signals%20and%20processes.md): exceptions.cc 25, signal.cc 19, sigproc.cc 14, pinfo.cc 8, spawn.cc 19, dcrt0.cc 7, posix_timer.cc 7, sched.cc 6
- [Threads, semaphores, message queues and AIO](Known%20bugs%20in%20winsup/Threads%2C%20semaphores%2C%20message%20queues%20and%20AIO.md): thread.cc 34, mtx.c 2, posix_ipc.cc 5, mqueue.cc 18, aio.cc 13
- [Files and paths](Known%20bugs%20in%20winsup/Files%20and%20paths.md): syscalls.cc 29, path.cc 21, mount.cc 18, base.cc 15, disk_file.cc 22, pipe.cc 9, dtable.cc 12, flock.cc 12, ntea.cc 8, quotactl.cc 5
- [Directories that Cygwin makes up](Known%20bugs%20in%20winsup/Directories%20that%20Cygwin%20makes%20up.md): virtual.cc 13, proc.cc 12, process.cc 12, procsys.cc 14, registry.cc 16, dev.cc 6, dev_disk.cc 8, netdrive.cc 9
- [Permissions and users](Known%20bugs%20in%20winsup/Permissions%20and%20users.md): acl.cc 11, posixacl.cc 13, base.cc 7, uinfo.cc 11
- [Sockets and network](Known%20bugs%20in%20winsup/Sockets%20and%20network.md): socket_inet.cc 30, socket_local.cc 14, net.cc 17, netdb.cc 4, minires.c 8, minires-os-if.c 8, inet_network.c 3, rexec.cc 5, syslog.cc 3
- [Memory and DLLs](Known%20bugs%20in%20winsup/Memory%20and%20DLLs.md): mmap.cc 20, dll_init.cc 9, dlfcn.cc 6
- [Strings, locales and mathematics](Known%20bugs%20in%20winsup/Strings%2C%20locales%20and%20mathematics.md): strfuncs.cc 13, nlsfuncs.cc 15, regcomp.c 6, engine.c 7, glob.cc 16, glob_pattern_p.cc 2, fnmatch.c 7, strptime.cc 9, strfmon.c 10, powl.c 3, expm1l.c 2, acoshl.c 3
- [Sound and serial ports](Known%20bugs%20in%20winsup/Sound%20and%20serial%20ports.md): dsp.cc 17, mixer.cc 6, serial.cc 19
- [Other functions](Known%20bugs%20in%20winsup/Other%20functions.md): bsdlib.cc 12, assert.cc 4, sysconf.cc 4
- [cygserver](Known%20bugs%20in%20winsup/cygserver.md): process.cc 1, sysv_msg.cc 8, sysv_sem.cc 3
- [Utilities](Known%20bugs%20in%20winsup/Utilities.md): cygcheck.cc 25, strace.cc 20, ssp.c 14, path.cc 15, mount.cc 9, umount.cc 2, regtool.cc 17, setfacl.c 9, getconf.c 6, gencat.c 10, newgrp.c 8, chattr.c 5, lsattr.c 4, bloda.cc 2
- [Tests](Known%20bugs%20in%20winsup/Tests.md): symlink01.c 5, rename01.c 3, getpgid01.c 1, pipe10.c 1, getppid02.c 0, execl01.c 1, execle01.c 0, execlp01.c 0, execv01.c 0, execve01.c 1, execvp01.c 0, write_log.c 4

An entry looks like `- LINE (severity): what goes wrong. Fix: an idea. [PROGRAM]`. The fixes that somebody tried in a changed DLL say so, e.g. with "(Tried.)". The others are only ideas. Each agent chose the severities for its own file, so they aren't comparable between files.

## How sure this is

- All but 14 of the 1183 bugs had a program or script that showed the bug on Windows 11 with the DLL and utilities of 235c9b06c8e2. After the fixes, all of these ran again, except those of the utilities and the tests, and what printed `ok` was removed, if a fix explains it. Some races need several runs, or a busy VM, such as flock.cc:1110.
- The other 14 say that they only showed with a changed DLL or a copy of the code on Linux, or were only read.
- The programs in C also ran on Linux. Two thirds print `ok` there, and the others use Windows functions or need something that the sandbox lacked, such as root, a network or a locale. None of them contradicts an entry.
- 84 of the bugs were found by two agents, each on its own.
- Nobody has read every entry critically, so a severity, a cause or a fix may be wrong. Reviewers already found a few fixes that would do harm, and these are corrected, but there may be more. Run the program before you fix something.

## The programs and the details

They are in [prime/bugs](../prime/bugs/README.md), in a directory for each source file. `bugs.md` there has the cause, an example, the command and its output for each bug, and what the agents checked and found to be right. `./run signal/PROGRAM.c` runs a program on Windows.

## Worth fixing next

Lost or wrong data:

- socket_local.cc:725: `close()` with unread data destroys the answer that the peer hasn't read yet. 1453: datagrams get lost if the receiver is slow.
- disk_file.cc:1973: `pread()` and `pwrite()` in several threads mix up the offsets, if the file can't be opened again.
- pty.cc:840: Ctrl+D after a line that isn't read yet is lost.
- dtable.cc:460: writing to stdout fails if a Windows program has opened it for appending.
- sec/base.cc:487: new files in directories that Windows programs made get the mode 0604.

Signals, processes and threads:

- thread.cc:2444: two threads can own a new `pthread_rwlock_t` at once. 2885: `sem_timedwait()` returns the error number. 561: a program whose last thread is detached crashes at its end, and loses what stdio had buffered.
- sigproc.cc:308: `waitpid()` misses a signal that comes just before it waits.
- exceptions.cc:842 and 663: a fault whose signal is blocked loops forever, and handlers aren't called for faults in functions of Cygwin.
- spawn.cc:549: two threads that start processes at once mix up what `waitpid()` needs.
- aio.cc: see below.

Crashes: strptime.cc:787, glob.cc:503, mqueue.cc:542.

## Opportunities to simplify

- `cygserver` no longer needs its cache of processes (process.cc and process.h, 677 lines), since it has a handle of the client during each request. It only refuses more than 62 processes (cygserver-process/cache.c). Without it, `msg.cc`, `sem.cc` and `shm.cc` don't need `cache->process()` and `client->release()`, and `cygserver.cc` needn't wait for `cache.running()`. The options -c and -p and the settings `kern.srv.cleanup_threads` and `kern.srv.process_cache_size` must still be accepted, because an unknown one in `cygserver.conf` ends `cygserver`.
- aio.cc is wrong in nearly everything that it does (13 bugs are left). Writing it anew may be easier than fixing it.
- socket_inet.cc and socket_local.cc contain the same code for `accept()`, sending and receiving, so more than 10 bugs are in both. It could move into `fhandler_socket_wsock`.
- The directories that Cygwin makes up share bugs because each has its own copy of a check. `flags & O_WRONLY`, which misses O_RDWR, is in 9 files.
- `winsup/utils/path.cc` has its own parser of `/etc/fstab`, which differs from that in mount.cc in many ways. `utils/profiler.cc` began as a copy of strace.cc, and both start programs in the same wrong way.
- `ssp` ends every Cygwin program while it starts. If nobody misses it, it could go.
- Nothing uses `testsuite/libltp/lib/write_log.c`. The tests `execl01`, `execle01`, `execlp01`, `execv01`, `execve01`, `execvp01`, `getpgid01`, `getppid02` and `pipe10` pass even if the function that they test is broken.

## Fixed upstream, but not taken on purpose

- pty.cc:5113: c49a076dbcae has a side effect. If a terminal is alone in its own console, and the pseudo console is off (`CYGWIN=disable_pcon`), Ctrl+C no longer reaches Windows programs. The next rebase on upstream will bring it.

## Found by the way

Most of these have no program. The first ones matter for security:

- Any user can keep `cygserver` from starting, by creating its pipe first. Programs don't trust that pipe, so they work as if there were no `cygserver`.
- Without `/etc/resolv.conf`, the resolver asks Windows, which returns the dots in a label unescaped, so a name from a hostile DNS server can look like another one.
- `getpeereid()` of a socket whose peer has another DLL looks at the process that made the TCP connection. If that passes on what others send, as `ssh -D` does, they count as its user.
- socket_local.cc: if a server of a Unix domain socket is killed, somebody who has opened its semaphore `socket-user.PORT.0` before can listen on the same port. Clients that still connect to the old socket file then take them for the user of the server. Only read.

The others:

- fifo.cc: other users can't open a FIFO, whatever its mode is, because the named pipe behind it only lets its creator, administrators and SYSTEM in.
- posix_timer.cc: `exec()` ends the timer of `alarm()` and `setitimer()`, unless a Windows program has started the process.
- posix_ipc.cc: `shm_open()` with O_CREAT and O_EXCL on a symbolic link fails with ELOOP instead of EEXIST.
- net.cc: `send()`, `recv()`, `sendto()` etc. cut lengths to 32 bits. `MAX_RW_COUNT` and `limit_iovec()` in miscfuncs.h would do.
- socket_local.cc: if a child connects a datagram socket, the parent's isn't connected. `chmod()` of a socket's file by SYSTEM fails with EBADF.
- pty.cc: two programs that change the size of a terminal at the same moment can leave the pseudo console with a wrong one. If two processes write to the same master, half a line can get stuck in one of them.
- cygserver.cc: if an elevated user starts it on a busy machine, it ends right away with status 0 and no message, about once in 500 times.
- pinfo.cc: `_pinfo::cwd()` writes before its buffer if a Windows program has an empty working directory. Only read. While a Windows program is being started, its `/proc/PID/environ` is that of its parent.
- path.cc: `open()` of a WSL symlink with a target of about 16000 characters fails with EIO, and `rm` can't delete it.
- mount.cc: `conv_to_posix_path()` doesn't count the cygdrive prefix when it checks the length. Only read.
- A program with another DLL, started through `cmd.exe`, hangs if its stdin is the console of a Cygwin program.
- mm/malloc_wrapper.cc:183: `posix_memalign()` accepts the alignments 0, 1, 2 and 4, where Linux fails with EINVAL. Only read.
- mm/cygheap.cc:116: blocks of up to 32 bytes have bucket number 0, which looks like a null `ptr`, so they aren't freed after `exec()`. Only read.
- mm/heap.cc:138: if the heap has grown beyond its first 512 MB, a forked child reserves more than `max` says, so its next `sbrk()` beyond `max` fails. `malloc()` then uses `mmap()`. Only read.
- net.cc:225: `find_winsock_errno()` lacks a `return` before `geterrno_from_win_error()`. No call was found that shows it.
- nlsfuncs.cc:301: after a UTF-8 sequence of 4 bytes that lacks its last byte, `strcoll()` and `strxfrm()` take the next character for a blank. Only read.
- regex/engine.c: in charsets such as SJIS and GBK, the second byte of a character can be an ASCII character. `stepback()` then takes it for a character of its own, so `(.+)\>` can still crash. Only read.
- After Windows has ended a program with 0xC0000409, bash sees the exit status 0 (`prime/bugs/fhandler-mixer/ff.c`). Nobody has looked for the cause.
