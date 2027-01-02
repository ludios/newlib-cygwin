A personal fork of [newlib-cygwin](https://sourceware.org/git/?p=newlib-cygwin.git), the source code of [Cygwin](https://cygwin.com/). It makes terminals faster, fixes hangs and lost keyboard input in them, fixes crashes and hangs in programs with several threads, fixes lost data and hangs with sockets, closes more than 60 security holes, and fixes about 200 bugs in functions of the C library, such as `scanf()` and `strtold()`.

The changes were written by an LLM, Claude Opus 5.6. Use at your own risk.

The branch `prime` is upstream's development version (`main`) plus these changes. Nearly all of them are in `cygwin1.dll`. Three programs also have fixes, `cygserver.exe`, `cygpath.exe` and `setfacl.exe`, so these four files are what you build and install. They are for 64-bit Cygwin, not for MSYS2.

Speed:

- Programs that wait for keys with `select()` or `poll()`, such as bash and vim, notice a key after 0.1 ms on average instead of 8 ms.
    - While they wait, they wake up once per second instead of 64 times, so idle shells use less CPU time.
- Programs that run others in a pty, such as tmux, screen and sshd, notice output after about 1 ms on average instead of 8 ms.
    - This only applies to output that comes within 24 ms after they started to wait, as the echo of a key does. After that, it is 8 ms, as in upstream.
- Output goes through a pty at more than 50 MB/s (if the terminal keeps up) instead of 5 MB/s.
- The two improvements of output need Windows 10 version 1803 or later.

Security fixes. Most of them matter if several people or services use the computer. Other users can no longer do this:

- Read or change the memory of any program through `cygserver`, use the shared memory, message queues and semaphores of others without permission, or crash or stop it, or take its place to get passwords from `passwd -R`.
    - So only a `cygserver` that runs as SYSTEM, as an administrator or as the same user counts now. Others can still keep yours from starting.
- Claim to be you when they connect to a Unix domain socket: `SO_PEERCRED` and `getpeereid()`, which e.g. ssh-agent uses, ask Windows who is there instead of believing what the other side says.
    - If the other side uses another DLL, such as the ssh of Git for Windows, that only works for programs of the same user or SYSTEM. With other users, both fail with ENOTCONN. And if such a program passes on the connections of others, as `ssh -D` does, these count as its user.
- Connect or send to a Unix domain socket without write permission for its file, as on Linux, or get one end of a `socketpair()`.
    - Datagrams only get from one program to another if both use this DLL. They can have up to 65475 bytes.
- Crash your programs, or make them do something else, with files that somebody only has to look at, e.g. with `ls`: a crafted `.lnk` file or a WSL symlink, an extended attribute with a long name, or a directory whose path has more than 4095 characters.
- Choose which file `shm_open()`, `sem_open()` or `bind()` use, with a symbolic link in `/dev/shm` or `/tmp`.
- Use a semaphore that the umask should keep from them. In upstream, `sem_open()` ignores it.
- Get access in spite of an ACL entry such as `user:NAME:---`, because a group of theirs has it. For files that exist already, this is true after the next `chmod` or `setfacl`. It doesn't apply to SYSTEM and administrators. Also, `setfacl -b` and `setfacl -x` no longer give somebody more permissions, and directories that a service makes as SYSTEM get the mode that it asks for.
- Run a command through an argument that you pass to a batch file, e.g. one with `&`.

And:

- DNS servers, or who pretends to be one, can no longer crash or hang programs that use the resolver of Cygwin, such as `res_query()` and `gethostbyname2()`. It also chooses the numbers and ports of its queries at random, so that it's hard to forge an answer.
- `popen()`, `system()` and `spawnv()` no longer make a service that has called `seteuid()` the former user again.
- Comments in `/etc/passwd`, `/etc/group` and `/etc/shells` no longer count as entries.
- `PATH` no longer gets the current directory from a stray quote in the `PATH` of Windows, and `spawnlp()` no longer finds programs there.

Bug fixes for terminals:

- A terminal that is closed or killed during a flood of output, or after Ctrl+S, no longer hangs. In upstream, not even SIGKILL ends it.
    - If the process that made the pty closes it while a Windows program writes to it, and another process keeps it open, but doesn't read, the first one still waits.
- Windows programs no longer lose their keyboard input. In upstream, they get none after another program in the same terminal has done one of these things, until that program ends:
    - It left `read()` with `longjmp()` after a signal. For example, dash does that after Ctrl+C at its prompt.
    - It cancelled a thread that was in `read()`.
    - It waited for input on one descriptor and for output on another, as ssh does.
- What you type while a Windows program starts reaches it. In upstream, it sometimes gets something like `^[[1;1R` instead: a part of the terminal's answer to the question where the cursor is.
- `kill` and `timeout` end a Windows program that writes all the time. In upstream, not even SIGKILL does, until the program pauses.
- When a Windows program ends, the shell shows its prompt, even if another Windows program writes to the same terminal all the time. In upstream, it waits until that one pauses.
- A nonblocking `write()` to a pty fails with EAGAIN if the pty is full. In upstream, it waits. And `poll()` and `select()` know that a pty or a FIFO is full, or that output was stopped with Ctrl+S, so that programs don't need a whole CPU core while they wait.
- If a program passes an invalid pointer to `read()` or `write()`, the terminal no longer hangs. In upstream, it does until the program ends.
- `open()` on a console no longer fails now and then with EACCES if many programs start at the same time.
- `select()` and `poll()` fail with EINTR if Ctrl+C interrupts them in a console. In upstream, `errno` can be 0 then.
- `fork()` no longer fails now and then in a terminal such as tmux while Windows programs start and end in it.
- `dup()` of a terminal's descriptor no longer makes `read()` return 0 in a process that has no controlling terminal. And a new pty accepts input even if `tcflow()` had stopped that of an earlier one.
- Ctrl+C during a flood of output no longer blocks the terminal if the shell is dash. In upstream, the shell keeps a lock, so nothing can write to the terminal anymore. And signals such as that of `alarm()` can interrupt a `write()` that waits.
- After Ctrl+S, `stty size` works and new shells start. In upstream, they hang until Ctrl+Q. tmux can open and close windows then, too.
- The terminal no longer hangs if you press a key just when a Windows program starts or ends, or if you paste thousands of lines at once. They all arrive, even if the program reads slowly. And it no longer crashes if you paste more than 32 KB into a Windows program.
- If you stop a program with Ctrl+Z while it reads or writes, the others in the terminal can go on.
- In a console, programs notice each change of the window's size, and get the first key that you press afterwards. The output of a NUL byte after an ESC no longer crashes the program, and a program that ignores Ctrl+C can go on waiting for keys. And Home, End and F1 to F12 send what they do in xterm, as `TERM` says.
- Opening and closing ptys no longer leaves two or three handles open each time. The same is true for each call of `system()`, `popen()` and `spawn()`, which left one.
- If a program is ended with the Task Manager or `taskkill /F` while it writes to a console, the others in this console no longer hang. In upstream, that happens if another program is started right afterwards, and lasts until that one ends.

Bug fixes for programs in which one thread closes a descriptor (of a file, pipe, socket, terminal etc.) while another thread uses it:

- `read()`, `write()`, `fstat()`, `mmap()`, `select()`, `poll()`, `recv()` and other functions no longer use freed memory. In upstream, that can crash the program or damage its memory. For example, a program crashes or hangs within seconds if one thread keeps writing while another one keeps closing and reopening the descriptor.
- If the descriptor is a terminal, all programs that use this terminal can go on. In upstream, they can hang until the thread that used the descriptor ends, because it keeps a lock that it can no longer release.
- A thread that waits for a socket in `recv()`, `accept()`, `poll()` etc. notices at once that it was closed. In upstream, it often keeps waiting, because it uses handles that Windows has given to something else by then. That can also make other sockets hang.
- `poll()` reports POLLNVAL for the closed descriptor, and still tells which of the others are ready. In upstream, it fails, keeps waiting or crashes.
- If the descriptor is replaced, e.g. with `dup2()`, `select()` and `poll()` go on with the new file. In upstream, they often keep waiting for the old one.
    - They can take a second to notice that a terminal was closed or replaced. With a timerfd or a signalfd, they don't notice it while they wait, as on Linux.
- `dup2()` replaces a descriptor in one step. In upstream, the descriptor is closed for a moment, so other threads that write to it just then get EBADF.
- `close()` on a Unix domain socket no longer hangs if the other thread is in `connect()` and the server doesn't accept the connection.

Bug fixes for sockets:

- `send()` no longer loses data after a timeout (`SO_SNDTIMEO`). In upstream, it can leave out a piece and go on after that, and what it returns doesn't tell.
- `send()` no longer hangs if another thread receives on the same socket. In upstream, it can wait forever for space that is there already.
- `poll()` and `select()` no longer miss data if another thread or process uses the same socket. In upstream, they sometimes keep waiting although there is something to read. (Very rarely, they still notice it only after a second.)
- `close()` returns when the time of `SO_LINGER` is over. In upstream, it waits until the other side has read everything, and meanwhile, other threads hang when they open or close something.
- Unix domain sockets:
    - While one thread waits in `connect()`, others can use the socket. In upstream, `poll()` waits, too, whatever its timeout is. And if threads of one process connect to each other all the time, they can hang forever.
    - A client that connects to the socket's TCP port and sends nothing no longer makes other threads of the server hang in `open()` and `close()`. And if `accept()` rejects a client, it no longer leaves handles open.
    - A listening socket still accepts clients if the program calls `connect()` on it by mistake. In upstream, it rejects all of them then.
- `connect()` can be called again after it failed or was interrupted by a signal. And it returns if another thread polls the same socket. In upstream, it can wait forever then, or return the wrong result.
- A child can call `connect()` on a socket that its parent has made, and then both can use it, also with `SO_PEERCRED`. In upstream, that fails with Unix domain sockets, and with others, even a nonblocking `connect()` waits, for up to 21 seconds.
- `shutdown()` and `getpeername()` work in each process that has the socket, and with duplicates of the descriptor, though the name of a Unix domain socket can be empty then. In upstream, they sometimes fail with ENOTCONN. For example, a server might never see the end of what bash has sent with `/dev/tcp`.
- `recv()` with MSG_WAITALL returns when the other side closes the connection. In upstream, it uses a whole CPU core forever.
- `recv()` fails at once if a TCP or Unix stream socket isn't connected. In upstream, it waits forever, or fails with EAGAIN, so the `ssl` module of Python 3.12 can't wrap a socket before it is connected.
- After `shutdown()` with SHUT_RD, `connect()` still works, and `recv()` returns 0 if there is nothing to read. In upstream, `connect()` fails, and `recv()` can hang then, and not even SIGKILL ends it.
- `accept4()` respects `SOCK_NONBLOCK` and `SOCK_CLOEXEC`, also if the listening socket has other settings.

Bug fixes for functions of the C library (newlib). They now do what they do on Linux, with glibc:

- `popen()` and a `freopen()` that fails no longer hang if another thread calls `fork()` or `posix_spawn()` at the same time.
- `wordexp()` with WRDE_NOCMD no longer runs commands. In upstream, some words get around that. And it no longer hangs if the words expand to more than 64 KB, or delays signals. It accepts words such as `-a` and `if`, keeps newlines in the names of files, and takes half the time.
- Databases made with `dbm_open()` no longer lose or damage records. In upstream, that happens in normal use, e.g. when a longer value replaces another one, and after errors. And `dbm_nextkey()` returns each key once, also if the program reads or deletes records meanwhile.
    - The files stay the same, so the official DLL can use them, too. But the new one can't repair what is already damaged.
- `strtold()` no longer hangs or returns wrong numbers just below powers of 2, and reads hexadecimal numbers right. `wcstod()` no longer returns 0 because of a character after the number. `strtof()` always returns the nearest number.
- `wscanf()` and `swscanf()` can read `long double`, hexadecimal numbers, infinity and ranges such as `%[a-z]`, and keep to widths and to `%n`. In upstream, they get many of these wrong, and `%mc` writes beyond its memory. Some of this is also true for `scanf()`.
    - `%5c` now fails if fewer than 5 characters are left, as in glibc since version 2.42.
- `printf()` accepts flags and widths for numbered arguments, as in `%1$-10s`, and `wprintf()` any numbered arguments. In upstream, they print garbage or crash.
- If several threads print to stderr with `fprintf()`, it no longer mixes their lines. And after one error, `fwprintf()` and `fprintf()` don't fail forever.
- `printf()` fails with EOVERFLOW if the text is longer than INT_MAX. In upstream, it can write beyond its memory then.
- `exit()` and `fflush(NULL)` also write what is left in streams of `fopencookie()`, `funopen()` and `fmemopen()`.
- `open_wmemstream()` stores wide characters. In upstream, it stores multibyte ones, so the string is garbage. After `fseek()`, the string of `open_memstream()` is still complete, and `fmemopen()` no longer leaves a NUL in it.
- `strftime()`: `%s` agrees with `mktime()`, `%z` keeps the minus sign of offsets such as -00:30, and dates in Persian, Burmese and other locales with digits of their own are right. It no longer makes `localtime()` in other threads return wrong times.
    - `%s` with the result of `gmtime()` now takes it as local time, and `%F` doesn't fill years before 1000 with zeros, as in glibc.
- `ecvt()`, `fcvt()` and `gcvt()` no longer write beyond their memory or return a tenth of the number.
- Complex functions such as `casin()`, `catan()`, `ctan()`, `csqrt()` and `cexp()` are right for large and small numbers, and for infinities. In upstream, they often return NaN, or have the wrong sign.
- `sincos()` is as accurate as `sin()` and `cos()`, `tgamma()` is almost exact, and `llround()` returns large numbers unchanged. In upstream, `sincos(1e22)` is wrong from the first digit. (GCC calls `sincos()` if a program needs both.)
- `mrand48()` and `jrand48()` also return negative numbers.
- `envz_get()` etc. no longer take the end of a longer name for the name, and `argz_replace()` no longer hangs.
- `xdr_long()` reads negative numbers right, and `xdrrec_create()` streams that don't block can receive records in pieces.
- Emoji no longer crash programs in a GB18030 locale.
- `errno` is no longer set to 0 by functions that succeed, such as `open()` with a relative path.
- `pthread_timedjoin_np()` joins a thread that has already ended, even if the time has passed.

Bug fixes for processes and signals:

- A signal to a process that is just starting another program with `exec()` no longer gets lost. In upstream, it does, even SIGKILL.
- `waitpid()` can wait for a process group, and fails at once if no child matches. In upstream, it always fails with a group, or waits until no children are left.
- SIGKILL and SIGSTOP work while a program waits in `sigwait()`, and a blocked signal no longer keeps others away, such as SIGTERM and Ctrl+C.
- A program with several threads can be stopped with Ctrl+Z or SIGSTOP. In upstream, it sometimes hangs then: neither `fg` nor SIGKILL works, and `ps` hangs, too.
- A subshell notices that its children have ended, even if a signal arrived while it was made with `fork()`.
- `fork()` no longer hangs while another thread waits for input in `getchar()` or `fgets()`.
- If `cygwin1.dll` is replaced by another version while a program runs, `fork()` fails. In upstream, the child can run the program from its beginning instead, so a script does everything twice.
- Signal handlers get the exit status of the child in `si_status`, and `fg` and SIGCONT cancel a Ctrl+Z that a program has blocked.
- When Windows programs such as Python and Node.js start a Cygwin program, it gets the right arguments, also if these contain quotes and backslashes. As in upstream, it replaces wildcards such as `*.c`, and `@FILE` with the words in that file. `strace` passes on all of these unchanged.
- Batch files get the right arguments from Cygwin programs, also if these contain characters such as `&` and `%`. Only one with a line break makes `exec()` fail. The batch file can also be in a directory with a space in its name.
- After a timeout of `pthread_mutex_timedlock()` or `mtx_timedlock()`, two threads no longer own the mutex at once.

Bug fixes for files:

- If a process is killed, others can go on using its pipe and its lock file. In upstream, `(echo a; sleep 3; echo b) | (timeout 1 cat; cat)` says "Permission denied" instead of "b", and two processes that wait for the lock of a killed one wait forever.
- `system()`, `popen()` and `exec()` no longer drop the program's `fcntl()` locks.
- If a signal interrupts a `write()` to a pipe, the result is right. In upstream, it can be less than what the reader gets, so programs send data twice. And writes of 1 MB are about 10 times faster.
- New memory from `calloc()`, and from `mmap()` without a file, is always empty. In upstream, it can contain what was there before `munmap()`.
- `posix_fallocate()` no longer damages the data of sparse files, `aio_write()` appends if it should (O_APPEND), and `pread()` and `pwrite()` use the right file after `exec()`.
- `read()` and `write()` work with 4 GB or more. In upstream, `read()` of exactly 4 GB returns 0. As on Linux, one call transfers at most 0x7ffff000 bytes.
- `aio_read()`, `aio_write()` and `lio_listio()` notify the program once, when everything is done, and then it can use its `struct aiocb` for something else. In upstream, they can notify it twice, or before the data is there. After 8 operations that failed, no others end, and `aio_read()` fails at the end of a file.
- After `sem_open()`, a program that closes all its descriptors no longer overwrites the beginning of another file when it ends. And threads can open and close the same semaphore.
- Symbolic links can lead to paths of up to 4095 characters. `realpath()` fails if the result is longer. In upstream, both can write beyond their memory.
- If `PATH` contains something that Cygwin can't convert, Windows programs still get the other directories.

Bug fixes for shared memory, semaphores and message queues of `cygserver` (`shmget()`, `semop()`, `msgsnd()` etc.), which also need the new `cygserver.exe`:

- They return -1 if something fails. In upstream, `msgrcv()` can return 4294967295, so programs go on with a message that they don't have.
- `shmat()` works in child processes, and in several threads at once. `semop()` of a child can use SEM_UNDO, too.
- `cygserver` no longer stops, hangs or uses a whole CPU core if its clients are killed.
- Any number of processes can use it at once. In upstream, these functions fail with EAGAIN in the 63rd one, and with the option `-p`, in the 311th at the latest.

Other bug fixes:

- `sort` no longer gives up if a line isn't valid UTF-8.
- Regular expressions of Cygwin's `regcomp()`, which bash uses for `[[ TEXT =~ REGEX ]]`: `[éa]` matches "é", basic ones accept letters such as "č", `\w` matches the underscore, and alternatives work together with `\1`. Some no longer crash or hang.
- `expm1l()` is right for small numbers, and `long double` has its full precision in all threads. In upstream, threads only have that of `double`.
- `dlsym()` with RTLD_DEFAULT finds the functions of Cygwin. In upstream, it can find one with the same name in Windows, such as `strtol()`, which has a 32-bit `long`.
- `fork()` no longer fails after `dlclose()` of a Windows DLL. And two threads can open and close the same library.
- `syslog()` no longer crashes the program with a long message, and no longer ends it with SIGPIPE if syslogd is restarted. It finds a syslogd that starts later, and works after the program has closed all descriptors, as daemons do.
- `poll()` reports a hangup (POLLHUP) of pipes, FIFOs and ptys, also if `events` is 0, as on Linux. In upstream, it doesn't notice it then.
- `ppoll()` and `pselect()` wait at least as long as they should. In upstream, `ppoll()` doesn't wait at all if it is less than a millisecond, and some long timeouts end too early. After an invalid pointer, they restore the signal mask.
- `select()`, `pselect()` and `ppoll()` fail with EINVAL if the timeout is invalid, and `select()` and `poll()` with EFAULT if a pointer is, instead of crashing or waiting. If somebody sets the clock back, they don't wait longer.
- `poll()` and `select()` only report a pipe or a FIFO as writable if 4096 bytes fit, or if it is empty, as on Linux. In upstream, programs that write shorter records need a whole CPU core while the pipe is almost full.
- `pipe()`, `popen()` and `fcntl()` with `F_DUPFD` fail with EMFILE if there are no descriptors left. In upstream, `pipe()` and `popen()` write outside of an array then.
- `poll()` returns at once, with POLLNVAL, if a descriptor isn't open. In upstream, if it has no timeout, it waits until another descriptor is ready, maybe forever. And it crashes if the number of the descriptor is huge.
- Closing one of two descriptors that share a `flock()` lock no longer drops the lock. In upstream, it does if the process also has an `fcntl()` lock on the file. And with `spawn()`, others can wait for such a lock until the new program ends.
- `recv()` keeps to the timeout `SO_RCVTIMEO`. In upstream, it waits about a quarter longer.
- `dup3()` with invalid flags no longer makes other threads hang when they open or close something. Neither do `accept()` and `fcntl()` with an invalid pointer, and `pthread_cancel()` during `dup2()`.
- `fcntl()` locks the right part of a file if `l_whence` is SEEK_CUR. In upstream, it ignores `l_start` then.
- `fcntl()` returns -1 instead of 22 if `l_whence` of a lock is invalid, and `socketpair()` closes its descriptors again if it can't return them.
- After `mmap()` beyond the end of a file, later anonymous mappings no longer fail with ENODEV.
- `FreeConsole()` no longer breaks Cygwin programs that have opened a console.
- `mkfifo()` and `mknod()` respect the umask.
- Opening a FIFO for reading and writing no longer hangs. In upstream, that happens once in tens of thousands of times.
- `poll()` on the writing end of a FIFO no longer makes a reader in another process hang. In upstream, it can, and not even SIGKILL ends the reader then.
- If a program has opened a FIFO with O_CLOEXEC and cleared the flag later, `fork()` no longer fails, and the child no longer closes other files by mistake.
- If a signal handler calls `fork()` while the program waits in `recv()`, or in `read()` on a timer, the child can go on with it, too. In upstream, that fails or hangs.
- If two threads call `posix_openpt()` at the same time, each gets a pty of its own. In upstream, they often get the same one.
- A timer of `timer_create()` or `setitimer()` goes on if one of its signals is lost, e.g. because the same one is already pending. In upstream, it never sends a signal again. The program no longer hangs if that signal is ignored, nor crashes if `timer_delete()` is called while a signal is pending or a thread of SIGEV_THREAD starts. And these threads get the attributes that were given to `timer_create()`, even if the program has destroyed them.
- Timers made with `timerfd_create()` also work in child processes. In upstream, `read()` fails there, unless the flag `TFD_CLOEXEC` is set.
- `signalfd()` also reports SIGHUP, SIGILL and SIGTRAP.
- `timerfd_create()` and `signalfd()` respect TFD_NONBLOCK and SFD_NONBLOCK. And `poll()` no longer reports a timer that has gone off before it was stopped.
- If `timerfd_settime()` gets an invalid pointer for the old value, other threads and processes that use the timer no longer hang. And `ioctl()` with `TFD_IOC_SET_TICKS` returns -1 if it fails.
- If a program plays or records sound with `/dev/dsp`, its child processes no longer hang when they exit or start another program. Neither does the program itself if a signal handler closes the device during `write()`. And a signal without SA_RESTART ends `read()` and `write()`.
- `open()` on `/dev/dsp` fails if there is no sound device, and invalid pointers make its functions fail with EFAULT instead of crashing the program.

The [commit messages](https://github.com/ludios/newlib-cygwin/commits/prime) have the details, and the notes list the bugs that are left, in Cygwin ([older ones](ai-notes/Testing%20a%20DLL%20and%20known%20bugs.md#older-bugs-left-alone) and [those found in January 2027](ai-notes/Known%20bugs%20in%20winsup.md)) and [in newlib](ai-notes/Known%20bugs%20in%20newlib.md). None of this has been sent upstream.

## 1. Build it, on Linux

	./build-dll

This needs Docker, and nothing else. It takes a few minutes the first time, and seconds after a small change. The result is the directory `dist/`.

## 2. Install it, on Windows

1. Copy the directory `dist/` to the Windows machine.
2. Double-click `install.cmd` in `dist/`. It asks for administrator rights.
3. Close the Cygwin programs that were running already, also mintty, and restart the services that use Cygwin, e.g. `cygserver` or `sshd`. The script lists them, and can end them all.

The script finds your Cygwin by itself, whether it is in `C:\cygwin64`, `C:\cygwin`, or elsewhere. If it doesn't, give it the directory: `install.cmd D:\cygwin64`. It keeps the files that it replaces, and puts them back by itself if Cygwin programs don't start with the new DLL.

Step 3 can wait, e.g. until you have saved your work, because the programs go on with the old files, which the script only renames. New terminals and programs work at once, but after some updates, they can't attach to a `tmux` from before. And most of the old programs can't start others anymore: a shell can't run commands then, and `sshd` can't accept connections. So if you are connected through `sshd`, let the programs run, and restart Windows when you are ready: if the script ends `sshd`, nothing starts it again.

To check that the fixes work on your Windows, run `test/run-all` from `dist/` in a Cygwin terminal. It takes about 6 minutes. The most important part is `test/pty`, which takes about a minute. The other tests need a Windows VM: `./test-dll -h` tells about them. On Windows versions before 10 1809, some of the tests with Windows programs fail, and before 10 1803, the two of the speed of output, too.

To check which DLL you have, run `uname -r`. For this one, it prints something like `3.7.0-dev-704-g83e10cb734f4.x86_64`: the last part is the commit that it was built from.

## Undo it

Double-click `undo.cmd` in `dist/`, then close the programs that were running, and restart the services, as above. It puts back the files that the last installation replaced: `bin\cygwin1-previous.dll`, `bin\cygpath-previous.exe`, `bin\setfacl-previous.exe` and `usr\sbin\cygserver-previous.exe`. If Cygwin's setup has installed a newer DLL since then, it asks first. Files such as `bin\cygwin1-unused-*.dll` are left if a program still uses them, and you can delete them later. To get the official files instead, reinstall the package `cygwin` with Cygwin's setup.

## Later

- **Cygwin's setup** installs the official files again whenever it updates the package `cygwin`. Double-click `install.cmd` again after that.
- **To get the newest changes from Cygwin:** `git pull --rebase https://sourceware.org/git/newlib-cygwin.git main`, then build and install again. If the installer says that the installed Cygwin is newer than this DLL, do this first.
