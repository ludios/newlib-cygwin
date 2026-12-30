# Testing a DLL and known bugs

## Test a DLL without touching the installed Cygwin

A program loads the `cygwin1.dll` in its own directory first. So make a private Cygwin in the Windows VM (`~/code/system/winvm`): `SOMEWHERE/bin` with the new DLL, the other DLLs of `/bin`, and the programs that you need. Its root directory is `SOMEWHERE`.

- Start its programs through `cmd.exe /c`, not directly from the installed Cygwin: two different DLLs don't work together as parent and child.
- A Windows program only gets a pseudo console if `SOMEWHERE` contains `usr/share/terminfo` and `bin/cygwin-console-helper.exe`, and if the test, as the terminal, answers `ESC[6n` with e.g. `ESC[1;1R`. Otherwise Cygwin silently does without one, and a test of pseudo consoles tests nothing.
- `dist/test/test-pty.exe` tests the fixes. Compile more tests with `docker run --rm -v DIR:/t -w /t newlib-cygwin-build x86_64-pc-cygwin-gcc ...`.
- Compile Cygwin's test programs in `winsup/testsuite/winsup.api` the same way. With the unchanged `main` (81b36b7f0f3a) and with the fixes alike, 281 of 290 pass. These fail in the VM: console-mode, ltp/setgroups01, ltp/setuid02, ltp/unlink08, msgtest, semtest, shmtest (the last three need cygserver), posix_spawn/win32, samples/sample-fail (on purpose).
    - Compile each with `-Ilibltp/include -D_GNU_SOURCE -w -std=gnu17`, and link it with a library made of `libltp/lib/*.c`, and with `-lntdll`. Run them with `TMPDIR=/tmp` and `PATH=/bin`: the inherited `PATH` contains the installed Cygwin's programs, which don't get any arguments from a program with another DLL.
    - CPython's tests are good for sockets: extract `Lib/test` of the same version into `SOMEWHERE/lib/python3.12`, and run e.g. `python3.12 -m unittest -v test.test_socket`. Compare each result with those of the DLL before the change, as 41 of 735 fail with both. asyncio's tests of Unix domain sockets hang with both.
    - pty-background-native also needs `/bin/pty-native-input.exe`: `zig cc -target x86_64-windows-gnu -o pty-native-input.exe winsup/testsuite/mingw/pty-native-input.c`.
    - For `/dev/dsp`, the VM needs a sound card. Add `-audiodev none,id=snd -device ich9-intel-hda -device hda-duplex,audiodev=snd` to the arguments of QEMU in `winvm.py`. Link the test devdsp with `-lwinmm`.
- To find races with `close()`, let some threads use a descriptor in a loop while another one keeps closing and reopening it, together with some pipes, for 10 seconds or more. If this hangs, look for mutexes that nobody can release: `NtQueryMutant()` with class 1 (`MutantOwnerInformation`) tells which thread owns one.

## Facts that took long to find out

- `usleep()` ends at a tick of the system timer, and so do upstream's sleeps in `select()`. So `test-pty`, which presses keys right after `usleep()`, always sees the longest delay, 15.8 ms with 3.6.12. With keys at random times, it is 8 ms on average. To measure an average, wait for a random time in a busy loop first.
- `CreateWaitableTimerExW` with `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` refuses security attributes (error 87), so pass NULL.
- Neither the larger `OUT_BUFFER_SIZE` nor the precise waits of the writer make ptys faster alone; it takes both.
- The pty pipes transfer messages. So a zero-byte `WriteFile` does wake up a thread that reads later, and `bytes_available()` returns the size of the first message only.
- `read()` on a slave has always waited for `input_available_event` alone, and `peek_pty_slave()` only looks at that event. So `select()` can wait for it, too, except for writing. But it still looks once per second for changes that nothing signals. With an endless wait, a program would hang if another thread closed the descriptor, or if its process group became orphaned while it waited, and `bg_check()` wouldn't clean up after a Windows program that crashed.
- The descriptor table holds a reference to each fhandler in it. So does each `cygheap_fdget`, `cygheap_fdenum` and `select_record`. And each fhandler of a terminal or `/dev/dsp` holds one to its archetype, so that is only deleted after the last `close()` and the last system call.
- What an fhandler frees only in its destructor is safe to use during a system call. That is fine for memory, and for the handles of the terminals' mutexes, which do no harm if they stay open. But other handles must be closed in `close()`, because some references are never dropped (see below). For example, an open handle of a console keeps its window open, even if no process is attached to it anymore. And `posix_openpt()` fails if the events of its pty still exist.
- `read()` might never return to its caller: `cygwait()` calls signal handlers itself (unless it gets `cw_sig_eintr`), and those of dash and less call `longjmp()`. A cancelled thread doesn't return either. So undo before both what must not stay, as `select()` and `fhandler_pty_slave::read_wait()` do.
- Windows gives the value of a closed handle to the next object at once. A thread that still waits for it gets stuck, and if the new object is a mutex, takes it, so that others hang, too. This makes the fault easy to reproduce: open pipes and sockets right after the `close()`. To make it hit a mutex, first open 0 to 7 other files.
- As a socket's event and mutex can't wait for the last reference to the fhandler either, `hold_events()` counts their users itself, and each of them calls `drop_events()` before anything that might not return, such as a signal handler. `get_socket()` keeps `close()` waiting until the end of the expression.
- Tests that open many sockets can use up the VM's TCP ports, as each `socketpair()` needs two of them for some minutes. Then `socketpair()` fails with EADDRINUSE, also in sshd, which closes all connections until ports are free again.
- To find uses of freed memory in the DLL, fill the data of each block with 0xdb in `_cfree()`, and check in `_cmalloc()` that it is unchanged. The check only finds writes. Reads show up as wrong results in Cygwin's test programs, e.g. a gid of -606348325, which is 0xdbdbdbdb. Without this, most of them have no visible effect.
- If a function has several `__try` blocks, a fault in any of them jumps to the first `__except`: `exception::myfault()` only looks at the first entry of the table. So don't take a lock between them. (`clock_nanosleep()`, `quotactl()` and `fhandler_disk_file::ioctl()` have several, too, but do no harm.)
- `close()` on a master also runs after SIGKILL, so whatever makes it hang makes the process unkillable.
- `PIPE_NOWAIT` can't be set on the master's reading end: the handle lacks the right for that.
- A fault (EFAULT) and a cancelled thread skip destructors, too. So never touch the program's memory while holding a mutex or the lock of the descriptor table: read from it once before (`touch_user_memory()`), or copy to it afterwards (`copy_to_user()`).
- A `cygheap_fdget`, `cygheap_fdenum` or `cygheap_fdref` in an `if` converts to the number of the descriptor, not to the fhandler. So `if (cfd)` is false for descriptor 0 and true for none at all. Compare with 0 instead: `cfd >= 0`.
- Without an unwind description, a function in assembler that faults leaves changed registers behind. `memcpy()` etc. have one now. Programs never saw wrong registers because of that, only the DLL's own code after a `__try` could have.
- `select.cc` includes `winsock2.h`, whose `POLLHUP` etc. have other values than those of `<poll.h>`. Don't use them there.
- The timers behind `select()`, `ppoll()` and `nanosleep()` tick every 15.6 ms, so shorter waits take that long.
- Hangups: `poll()` reports POLLHUP for a pipe or a slave only after everything has been read, and then also POLLIN. On Linux, both come at once. A slave notices within a second if nobody asks for POLLIN.
- Each process has one unnamed `attach_mutex`, because it can only be attached to one console. The named mutex of a pty tells other processes that somebody is attached to its console temporarily.
- `FreeConsole()` closes the standard handles, if Windows made them, i.e. if the process was started without `STARTF_USESTDHANDLES`. So nobody else may close them. `AttachConsole()` also works with a process that has ended, as long as somebody has a handle of it, and fails with error 6 if the process has no console. `ERROR_INVALID_FUNCTION` (1) means: try again.
- If a process is alone in its console, it can't come back after attaching to another one, as nobody is left to attach to.
- Winsock tells each network event only once, to whoever asks first, and that resets the event of the socket. So `evaluate_events()` records the events in shared memory and sets the event again. Nothing makes looking for events and starting to wait atomic, so whoever waits needs a timeout, too.
- Winsock keeps a copy of a socket's state in each process, and children get that of an earlier time: for a new socket of the parent, they don't know that it is nonblocking. If a child connects it, `getpeername()` still fails in the parent. `connect_state` is per process, too. So use `wsa_event` for what others must know.
- `wsa_event` is in memory that processes of all users share. So don't put secrets there.
- Unix domain sockets are TCP sockets, and both sides send a secret first. `af_local_connect()` does the client's part without waiting; until it is finished, `evaluate_events()` hides the events of the socket. A blocking `connect()` still waits for `accept()`, unlike on Linux: otherwise the program could send data to a wrong server. A socket with O_ASYNC skips the handshake, as in upstream.
- The writing side of a pipe sees the size of a pending `ReadFile()` as used space. `FH_PIPEW` has a workaround for this. FIFOs, masters and slaves don't need it, because their readers only read what is there.

## Older bugs, left alone

- If a process closes a master during a flood of output, while another one has it open, but neither reads nor closes it, `close()` waits. (If all of them close it, they discard the output.)
- `select()` and `poll()` don't notice that another thread closed or replaced a timerfd or a signalfd: nothing wakes them up, as they wait for its handle without a thread that looks at the descriptor. Linux doesn't notice it, either.
- If a thread keeps an fhandler alive in a system call and never returns from it normally, the fhandler is never freed after `close()`. That happens if the thread is cancelled, if a signal handler calls `longjmp()`, if a pointer from the program is invalid (EFAULT), and in the child if another thread forks meanwhile. That costs little memory each time. A list of the references of each thread could fix it, but would have to know which of them are gone after `longjmp()`, also if the program switches stacks.
- Except for sockets, a closed handle can still be used, and Windows may have given its value to another object by then. When waiting for the input of a terminal, `waited_for_closed_handle()` at least releases the mutex if it was one.
- If a client connects to the TCP port of a Unix domain socket and sends nothing, `accept()` waits for it, for about 3 s, and other clients have to wait. Only other threads of the server can go on.
- If a socket with `SO_LINGER` has other descriptors (`dup()`, `fork()`), `close()` still waits, unlike on Linux, and if it gives up, `SO_LINGER` is off for these, too. Winsock has no other way.
- `write()` on a master in canonical mode takes unlimited data without a newline. Linux drops what is longer than 4095 bytes.
- `select()` on a master still polls, about every 15 ms after the first 24 ms. An event would be better, but would need changes in all writers. mintty avoids it: it opens its end of the pipe with `FILE_FLAG_OVERLAPPED`, and keeps a read of 0 bytes pending (`src/ptypipe.c` there). The DLL could do the same for tmux, screen and sshd.
- After the peer has reset a connection, the first `recv()` fails with ECONNABORTED, not ECONNRESET, because `WSAEnumNetworkEvents()` says so. (The next one fails with ECONNRESET, while Linux returns 0.)
- After a failed `connect()`, `poll()` only reports POLLOUT, not POLLERR and POLLHUP.

## Not sent upstream

Nothing of this has been sent to Cygwin's mailing list. The first commit is also in `~/code/system/cygwin-select-patch`, as an email. Cygwin wants a `Signed-off-by` and, for a first contribution, a statement that the patch is under the 2-clause BSD license.
