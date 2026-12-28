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

## Older bugs, left alone

- If two processes have the master open, both stop reading, and both close it during a flood of output, they still hang.
- A nonblocking `write()` on a slave waits when the pipe is full, instead of failing with EAGAIN.
- `mmap()` uses `fh` after the scope of its `cygheap_fdget` has ended, so if another thread closes the descriptor meanwhile, it uses freed memory. The constructor of `mmap_record` looks at the table twice without a lock. (Only found by reading the code.)
- `select()` and `poll()` don't notice that another thread closed or replaced a timerfd or a signalfd: nothing wakes them up, as they wait for its handle without a thread that looks at the descriptor.
- If a thread keeps an fhandler alive in a system call and never returns from it normally, the fhandler is never freed. That happens if the thread is cancelled, if a pointer from the program is invalid (EFAULT), and in the child if another thread forks meanwhile.
- Except for sockets, a closed handle can still be used, and Windows may have given its value to another object by then. When waiting for the input of a terminal, `waited_for_closed_handle()` at least releases the mutex if it was one.
- `open()` on a console closes the standard input handle if that is one of a console. But if `AttachConsole()` made it, `FreeConsole()` closes it again, even if its value belongs to something else by then. (I measured the latter, but only found the bug by reading the code.)
- If many processes attach to consoles at the same time, `AttachConsole()` often fails with error 1, and then `open()` fails with EACCES.
- If `af_local_accept()` rejects a client, `accept4()` deletes the new fhandler without closing its event and mutex. So each rejected client takes one of the 2048 socket slots of the session until the server ends. (Only found by reading the code.)
- During the handshake of a Unix domain socket, `connect()` holds `wsock_mtx` until the server calls `accept()`. So if that takes long, other users of the same socket hang in `evaluate_events()`, except for `close()`. If another thread does close it meanwhile, but the socket has other descriptors (`dup()`, `fork()`), their users hang until the thread that called `connect()` ends: it still owns the mutex, but no longer has a handle to release it.
- `send()` can lose data on a blocking socket with `SO_SNDTIMEO`, in 3.6.12, too. It sends in pieces of `SO_SNDBUF` bytes, and if the timeout ends while it waits to send one, it goes on with the next. If the reader has made space by then, `send()` returns the number of bytes that it sent after the gap, as if they were the first ones. It also waits for the full timeout once per piece. By the code, the same can happen with `MSG_DONTWAIT`. The last `else if` in the loop of `send_internal()` should probably be a plain `else`.
- `close()` on a socket with `SO_LINGER` goes on waiting for the other side to read the data after the linger time is over (with 2 s, still after 10 s), in 3.6.12, too. Meanwhile, it holds the lock of the descriptor table, so other threads hang in `open()`, `close()` etc. If a signal interrupts it, the Winsock socket is never closed, as `__close()` compares the result with EINTR, not errno. (The latter only found by reading the code.)
- The event of a socket is shared by all its descriptors, also in other processes, and whoever looks for events resets it. So if that happens right after `close()` has set the event, a thread in `poll()` might not notice the `close()`. (Only found by reading the code.)
- `poll()` only looks once more after another thread has closed a descriptor. So it can still fail with EBADF if that happens twice during one call, and the first number was in use again at once.
- `poll()` ignores a descriptor whose `events` are 0, and doesn't report POLLHUP for a pipe without writers, only POLLIN. `ppoll()` rounds down to milliseconds, so it doesn't wait at all if the timeout is shorter than that.
- If a program passes an invalid pointer to `read()` on a slave, it fails with EFAULT, but keeps `input_mutex`. Then the terminal hangs as soon as it writes to the master.
- `set_switch_to_nat_pipe()` and `fhandler_termios::spawn_worker::setup()` keep pointers to fhandlers without a reference.
- Each `open()` of a pty slave replaces the global `attach_mutex` without closing the old handle, unless the process has another descriptor of that pty. If a thread owns the mutex of another pty just then, it can't release it anymore.
- `pipe()` doesn't check whether it got descriptors. If the table is full (3200), it writes to `fds[-1]` and returns 0, instead of failing with EMFILE.
- If `dup2()` on a terminal fails, because another thread is just opening the target descriptor, it closes the handles that the terminal's other descriptors use.
- `fcntl()` with `F_DUPFD` or `F_DUPFD_CLOEXEC` fails with EBADF instead of EMFILE if the table is full. `dup3()` accepts the flag `O_EXCL`, because `dtable::dup3()` uses it internally.
- With OPOST, one transfer can be one byte longer than `OUT_BUFFER_SIZE` (the buffer has space for it).
- `select()` on a master still polls, about every 15 ms after the first 24 ms. An event would be better, but would need changes in all writers. mintty avoids it: it opens its end of the pipe with `FILE_FLAG_OVERLAPPED`, and keeps a read of 0 bytes pending (`src/ptypipe.c` there). The DLL could do the same for tmux, screen and sshd.

## Not sent upstream

Nothing of this has been sent to Cygwin's mailing list. The first commit is also in `~/code/system/cygwin-select-patch`, as an email. Cygwin wants a `Signed-off-by` and, for a first contribution, a statement that the patch is under the 2-clause BSD license.
