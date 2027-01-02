# Bugs found in winsup/cygwin/fhandler/pipe.cc

[README.md](../README.md) explains this.

## /dev/stdin, /dev/stdout, /dev/stderr and /dev/fd/N can't be opened if a Windows program made the pipes

- Line 119, medium, ran on Windows.
- Problem: fhandler_pipe::open() expects a name such as /proc/PID/fd/pipe:[NUMBER], and looks for a descriptor with that unique ID. Only pipe_worker() gives a pipe such a name and ID. A standard descriptor that dtable::init_std_file_from_handle() makes from a pipe of a Windows parent has neither, so sscanf() fails and open() always returns ENOENT.
- Example: A Windows program (Python's subprocess, a CI runner, native make ...) starts Cygwin's bash with pipes as stdin, stdout and stderr: bash -c 'echo x > /dev/stderr' or 'tee /dev/stderr' or 'cat /dev/stdin'. Actual: No such file or directory. Expected: works, as with Cygwin's own pipes.
- Fix: In fhandler_pipe::init(), if uniq_id is 0, make one (NtAllocateLocallyUniqueId(), shifted left by 1, as bit 0 means the writing end), and call pc.set_posix ("pipe:[ID]") as pipe_worker() does. (Tried.)
- Run: `./run fhandler-pipe/native_names.c`
- Printed:

		BUG open ("/dev/stderr") returned -1, No such file or directory; expected a descriptor

## read() keeps the pipe locked if its signal handler calls longjmp() or the process is stopped

- Line 360, medium, ran on Windows.
- Problem: raw_read() holds pipe_mtx all the time while it waits for data, and cygwait() runs signal handlers and job control stops inside that wait. If a handler leaves read() with siglongjmp(), the mutex stays owned by the thread. If the process gets SIGSTOP or Ctrl+Z, it stays owned until SIGCONT. Meanwhile any other process or thread that reads from the same pipe hangs, even if there is data.
- Example: alarm() with a handler that calls siglongjmp() ends read() on an empty pipe (the usual timeout idiom); then 3 bytes are written, and a child reads. Or: a process is stopped with SIGSTOP in read(), and another one reads. Actual: read() hangs. Expected: returns 1 at once. read_stopped.c shows the second case.
- Fix: Release pipe_mtx before cygwait (select_sem, ...) in the loop, and take it again afterwards with cygwait (pipe_mtx, INFINITE). Tried with a changed DLL: cures both cases.
- Run: `./run fhandler-pipe/read_longjmp.c; ./run fhandler-pipe/read_stopped.c`
- Printed:

		BUG the child's read() didn't return within 5 s; expected: returns 1 at once

## A signal never interrupts write() to a full FIFO

- Line 606, medium, ran on Windows.
- Problem: After a signal without SA_RESTART, raw_write() only leaves its waiting loop if cygwait (pipe_mtx, 0) returns WAIT_OBJECT_0. FIFOs have no pipe_mtx, so this waits for nothing, returns WAIT_TIMEOUT, and the loop goes on for ever. Commit 691afb1f6d5a caused this.
- Example: alarm(1) with a handler without SA_RESTART, then write() of 4096 bytes to a full FIFO which nobody reads. Actual: the handler runs, but write() never returns. Expected: -1 with EINTR, as with a pipe and on Linux.
- Fix: Write (!pipe_mtx || WAIT_OBJECT_0 == cygwait (pipe_mtx, (DWORD) 0)) in the condition. (Tried.)
- Run: `./run fhandler-pipe/fifo_eintr.c`
- Printed:

		BUG FIFO: write() didn't return within 5 s after the signal; expected: -1 with EINTR

## Nothing, not even SIGKILL, ends a program that waits in write() on a Windows program's pipe

- Line 596, medium, ran on Windows.
- Problem: Pipes made with CreatePipe(), which Windows programs pass to their children, have synchronous handles. If such a pipe is full, NtWriteFile() itself blocks in the kernel instead of returning STATUS_PENDING, so raw_write() never looks for signals. The comment in init() says that signals should work with such handles, but only raw_read() takes care of that.
- Example: A Windows program starts Cygwin's yes.exe with a pipe as stdout, and doesn't read from it. Then kill -INT, kill -TERM and kill -KILL have no effect on yes, and alarm() can't interrupt such a write(). Expected: the signals end it.
- Fix: Only write what fits into the pipe, and wait for space in a loop that handles signals, as for line 634. Tried with a changed DLL: SIGINT ends yes at once.
- Run: `T=40 ./run fhandler-pipe/native_kill.c`
- Printed:

		BUG Killed: kill() = 0, process still runs after 3 s

## read() and nonblocking write() on a pipe go wrong with lengths of 4 GiB

- Line 327, medium, ran on Windows.
- Problem: The length is cast to ULONG, so 4 GiB (or whatever is left, if that is a multiple of it) becomes 0. raw_read() then reads 0 bytes again and again at 100 % CPU, and not even SIGKILL ends it. In raw_write() (line 567), nothing is written at first, but the 40 bytes in io.Information, which are left over from NtQueryInformationFile(), count as written, so the data goes out from offset 40 on.
- Example: write (fd, buf, 1UL << 32) on an empty nonblocking pipe: returned 65576, but the pipe got 65536 bytes, which begin with buf[40]. read (fd, buf, 1UL << 32) from a pipe with 3 bytes never returns (read_4gib.c). Expected: the true count, and 3.
- Fix: Limit len1 to 0x7ffff000 before the cast, in both functions, as Linux limits each read() and write().
- Run: `T=40 ./run fhandler-pipe/write_4gib.c; T=40 ./run fhandler-pipe/read_4gib.c`
- Printed:

		BUG nonblocking write() returned 65576, but the pipe got 65536 bytes, of which 0 are right; BUG read() didn't return within 6 s, not even after SIGALRM; expected 3

## read() hangs on another process's pipe opened through /proc/PID/fd/N

- Line 189, medium, ran on Windows.
- Problem: For a pipe of another process, open() duplicates only the pipe handle. pipe_mtx stays NULL, because open_with_arch() calls open_setup() only for devices with an archetype. cygwait (NULL, INFINITE) then waits for nothing but signals, so read() never returns, and with O_NONBLOCK it always fails with EAGAIN, while poll() says that there is data. select_sem isn't duplicated, either.
- Example: The parent has a pipe that contains 5 bytes; its child opens /proc/PPID/fd/N of the reading end with O_RDONLY, and reads 5 bytes. Actual: hangs for ever. Expected: returns 5.
- Fix: After init() in open(), duplicate fh->select_sem from the other process, if it has one, and call open_setup (flags), which creates pipe_mtx. (Tried.)
- Run: `./run fhandler-pipe/other_process.c`
- Printed:

		BUG read() from the reading end didn't return within 5 s, although the pipe contains 5 bytes

## The writing end of another process's pipe can't be opened through /proc/PID/fd/N

- Line 96, medium, ran on Windows.
- Problem: init() is meant to set bit 0 of the unique ID for the writing end, but tests GENERIC_WRITE in mode, which contains `O_` flags, instead of in the access mask a. So both ends have the same ID, and open() never finds the writing end, which it looks for as uniq_id + 1. It fails with EACCES, and also leaks the copy of the fhandler in fhr each time.
- Example: (echo x > /proc/PID/fd/1), if PID is another process of the same user whose stdout is a pipe. Actual: Permission denied. Expected: writes to that pipe.
- Fix: Test a & GENERIC_WRITE in init() (tried with a changed DLL: works), and free both fhr and fhw with cfree() on all paths of open() (now free() is used for memory of the cygheap in line 198).
- Run: `./run fhandler-pipe/other_process.c`
- Printed:

		BUG open (writing end, O_WRONLY) returned -1, Permission denied; expected a descriptor

## A pipe opened through /dev/stdin or /dev/fd/N can't be opened that way again

- Line 133, medium, ran on Windows.
- Problem: open() finds the pipe by the unique ID that is the number in its name pipe:[NUMBER]. But after it, fhandler_base::open_with_arch() (fhandler/base.cc) gives the new descriptor another, random unique ID, while the name stays the same. So if the original descriptor is closed, opening the new one through /proc/self/fd fails with ENOENT, or with EACCES if only the other end is found.
- Example: echo hi | sh -c 'cat /dev/stdin < /dev/stdin' Actual: cat: /dev/stdin: No such file or directory. Expected: hi. Likewise (echo x > /dev/stdout) > /dev/stdout.
- Fix: In open_with_arch(), don't call set_unique_id() for pipes: if (!nohandle () && !ispipe ()). Tried with a changed DLL: both the program and the shell command work.
- Run: `./run fhandler-pipe/reopen_twice.c`
- Printed:

		BUG second open() returned -1, Permission denied; expected a descriptor

## open() of a pipe through /dev/stdin or /proc/self/fd/N ignores O_NONBLOCK

- Line 142, medium, ran on Windows.
- Problem: For a pipe of the same process, open() copies the whole fhandler of the existing descriptor, including its O_NONBLOCK flag, and never looks at the flags of the caller. For a pipe of another process, the flag gets lost, too. On Linux, such an open() gives an independent descriptor with its own flags, and that is why programs do it.
- Example: fd = open ("/proc/self/fd/3", O_RDONLY | O_NONBLOCK) for a blocking, empty pipe, then read(). Actual: read() blocks. Expected: -1 with EAGAIN. The other way round, opening a nonblocking pipe without O_NONBLOCK gives a nonblocking descriptor.
- Fix: Call set_nonblocking (flags & O_NONBLOCK) after copy_from() and after init() in open(). (Tried.)
- Run: `./run fhandler-pipe/reopen_nonblock.c`
- Printed:

		BUG read() from the empty pipe returned -1, Interrupted system call; expected -1, EAGAIN

## ioctl (FIONREAD) fails with EPIPE at the end of a pipe

- Line 1172, medium, ran on Windows.
- Problem: PeekNamedPipe() fails with ERROR_BROKEN_PIPE if the writing end is closed and everything has been read, and ioctl() passes that on as an error. Linux reports success and 0 bytes. So a program that asks how much there is to read, e.g. after poll() has reported the end, gets an error instead of the normal end. (On the writing end, FIONREAD always fails with EINVAL, while Linux returns the number of bytes in the pipe.)
- Example: pipe (p); close (p[1]); ioctl (p[0], FIONREAD, &n). Actual: -1, EPIPE, n unchanged. Expected: 0, n = 0.
- Fix: If PeekNamedPipe() fails with ERROR_BROKEN_PIPE, set n to 0 and return success.
- Run: `./run fhandler-pipe/fionread.c`
- Printed:

		BUG ioctl (FIONREAD) at the end returned -1, Broken pipe, n = -5; expected 0, n = 0

## What else was checked

I read all of pipe.cc and what it relies on (cygwait, open_with_arch, pipe_data_available, init_std_file_from_handle); the fork hasn't changed the file, and upstream's current version is identical. Every bug was shown with the unchanged DLL, all but the 4 GiB and FIONREAD fixes were confirmed with a changed one, and all the test programs except fionread.c and native_kill.c/native_names.c (Windows only) gave the expected result on Linux, where fionread.c also did. These suspicions were wrong or left out: handle leaks (none found), nonblocking writes to closed or almost full pipes (right), a server that calls DisconnectNamedPipe() (read() fails, doesn't hang), fstatvfs() failing with EBADF (on purpose since 2007), and nonblocking writes to native ninja's pipes of size 0 (known limitation). Not reported: open (`\"/proc/self/fd/N\"`, O_RDWR) for the writing end can return the reading end if the process has both, because Windows has no handle for both directions and I couldn't tell what would be right.
