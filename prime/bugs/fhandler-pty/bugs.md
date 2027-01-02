# Bugs found in winsup/cygwin/fhandler/pty.cc

[README.md](../README.md) explains this.

## write() of more than 32 KB to a master overflows a buffer and crashes the terminal

- Line 2911, high, ran on Windows.
- Problem: While a Windows program with a pseudo console is in the foreground, fhandler_pty_master::write() copies everything into a temporary buffer of 32768 bytes (tmp_pathbuf::c_get()) without checking the length. That overwrites the heap of the writing thread: the process dies, hangs, or write() fails with EFAULT and keeps input_mutex. If the terminal's code page isn't UTF-8, nothing overflows, but what exceeds 32 KB is silently dropped although write() returns the full length.
- Example: `cmd /c set /p x=` runs in a terminal with a pseudo console, and a thread of the terminal does write (master, buf, 60000), e.g. for a paste. Actual: the terminal process dies silently with exit status 127 at its next realpath(). Expected: write() returns and the process goes on, as it does with 32768 bytes.
- Fix: Take at most NT_MAX_PATH bytes per write() in this branch (less for other code pages, because UTF-8 is longer) and return that number, or loop over such pieces.
- Run: `T=60 ./run fhandler-pty/overflow.c`
- Printed:

		BUG: the terminal's exit status is 0x2a00 after a write() of 32768 bytes, and 0x7f00 after one of 60000 bytes (expected: 0x2a00 for both)

## Terminal hangs forever in write() of a key when a Windows program ends

- Line 4920, high, ran on Windows.
- Problem: When a Windows program ends, its Cygwin stub holds input_mutex while transfer_input() waits until the terminal's forwarding thread has handled the input typed ahead. That thread may still be blocked because the output pipe is full, and only the terminal can empty it. If the terminal now writes another key, master::write() waits for input_mutex without a limit, so nobody can go on.
- Example: `type big.txt` (1 MB) runs with a pseudo console, the single-threaded terminal reads 4 KB at a time and sends a key every 33 ms (autorepeat). Actual: after a few seconds the terminal hangs in write(), and not even SIGKILL ends it. Expected: it gets to the end of the output. It also happens without a pseudo console if the terminal is busy for a moment.
- Fix: Don't let the thread that forwards output also handle the input: apply line_edit() in a thread of its own or in the next master::write()/read(). At least, limit the wait in transfer_input().
- Run: `T=60 ./run fhandler-pty/deadlock.c`
- Printed:

		BUG: the terminal hangs in write() of a key (expected: gets to the end), and SIGKILL doesn't end it

## A process waiting in write() to a terminal blocks all others, forever after longjmp()

- Line 1582, high, ran on Windows.
- Problem: fhandler_pty_slave::write() keeps output_mutex while it waits for space or for Ctrl+Q, and the wait calls signal handlers. If a handler leaves it with longjmp(), as dash's does, the mutex is never released, and every other process that writes to the terminal hangs. Without longjmp(), open(), TIOCGWINSZ, tcsetattr() and write() of all other processes still wait as long as the write() does, and SIGKILL doesn't end them.
- Example: In dash: `while :; do echo xxx; done`, Ctrl+C while the terminal is slower than the output, then `/bin/echo external`. Actual: nothing is printed anymore. Expected: external. Also: Ctrl+S, one process writes, then `stty size` or opening the tty in another process hangs until Ctrl+Q (blocked-write.c).
- Fix: Release output_mutex before each wait in process_opost_output() and take it again afterwards, as read_wait() does for read(). TIOCGWINSZ and open() hardly need the mutex at all.
- Run: `T=60 ./run fhandler-pty/longjmp.c`
- Printed:

		BUG: write() of another process hangs (expected: returns)  [longjmp.c; blocked-write.c: BUG: open() of the terminal hangs, TIOCGWINSZ hangs (expected: both return), SIGKILL has no effect (expected: ends it)]

## write() of over 128 KB of lines to a master with echo hangs forever

- Line 777, high, ran on Windows.
- Problem: master::write() writes the echo of each character into a blocking pipe of 128 KB, which only read() of the same master empties. If one write() produces more echo than that, it waits for itself, with input_mutex held. O_NONBLOCK doesn't help, and SIGKILL doesn't end the process.
- Example: On a new pty (canonical mode, echo), with a program that reads the slave: fcntl (master, F_SETFL, O_RDWR | O_NONBLOCK); write (master, lines, 200000). Actual: never returns. Expected: a short count or EAGAIN; Linux returns.
- Fix: Before line_edit(), limit the number of bytes to what fits into the echo pipe (space_in_pipe (echo_w)), and return a short count or EAGAIN, or drop the echo that doesn't fit, as Linux does.
- Run: `T=60 ./run fhandler-pty/echo-full.c`
- Printed:

		BUG: write() of 200000 bytes with O_NONBLOCK hangs (expected: returns), and SIGKILL doesn't end it

## Lines written to a master are lost when 128 KB of input are waiting

- Line 859, high, ran on Windows.
- Problem: The pipe to the slave never blocks: if it is full, WriteFile() succeeds with 0 bytes written. accept_input() doesn't notice, goes on with the next line, and then puts back the wrong bytes, as if only the end were missing. What is put back is only sent at the next write() to the master.
- Example: In canonical mode without echo, write 135093 bytes of numbered lines to the master until all are taken, then read the slave, e.g. a large paste into `cat > file`. Actual: write() takes everything, but only 131069 bytes arrive, and they are right only up to byte 130953. Expected: all lines, or a short count or EAGAIN from write().
- Fix: In accept_input(), stop at the first line that wasn't written completely and put back exactly the rest. In master::write(), don't take more than fits in canonical mode either, and send the rest when the slave has read, as is done for raw mode.
- Run: `T=60 ./run fhandler-pty/lost-lines.c`
- Printed:

		BUG: write() took 135093 of 135093 bytes, read() returned 131069, which are right up to byte 130953

## tcdrain() on a terminal hangs until all typed input has been read

- Line 5149, high, ran on Windows.
- Problem: fhandler_pty_common::tcdrain() waits until get_handle() has no data. For a slave, that handle is its own input, not its output. So a program that calls tcdrain() while there is type-ahead waits for input that only it would read.
- Example: Type a line before the program reads, then tcdrain (0). Actual: hangs as long as nobody reads the line. Expected: returns at once, because all output has been taken. tcdrain() of a master with unread output hangs, too; Linux returns.
- Fix: Return 0 at once for ptys, as Linux does: what has been written is in the pipe already.
- Run: `T=30 ./run fhandler-pty/tcdrain.c`
- Printed:

		BUG: tcdrain() of a slave with type-ahead hangs (expected: returns)

## Ctrl+D typed after a line that isn't read yet is lost; read() hangs

- Line 840, high, ran on Windows.
- Problem: The end of file isn't put into the input, but into one variable per terminal, read_retval, and the input event. If there is unread input before or after Ctrl+D, the variable gets overwritten or the reader of the line clears the event. Then the reader never sees the end of the file.
- Example: write (master, "abc\n\004", 5), then two read() of the slave, e.g. pexpect's sendline() and sendeof(), or a user who is faster than the program. Actual: 4, then the second read() waits forever. Expected: 4, then 0.
- Fix: Queue the EOF in order with the data, e.g. as a message of 0 bytes in the pipe, which transfers messages anyway, and let read() return 0 when it takes that message.
- Run: `T=30 ./run fhandler-pty/eof.c`
- Printed:

		BUG: 1st read() of the slave: 4 (expected: 4), 2nd: waits (expected: 0, the end of file)

## After dup() and close() of a master, its threads use the deleted fhandler

- Line 4692, medium, ran on Windows.
- Problem: The control thread and the forwarding thread keep a pointer to the fhandler of the first descriptor (p->master = this; also line 4704). If the program duplicates the master and closes the first descriptor, that object is deleted, but the threads go on using and changing it. The memory soon belongs to another fhandler.
- Example: d = dup (m); close (m); open another pty m2/s2; write (m2, "abc", 3); tcflush (s, TCIFLUSH) on the first pty; write (m2, "def\n", 4); read s2. Actual: "def", because the flush deleted what was typed on the other terminal. Expected: "abcdef". tcflush() of the first pty also no longer deletes its own half-typed line.
- Fix: Give the threads a pointer to the archetype, which lives as long as any descriptor is open, and keep the half-typed line (readahead) there, too.
- Run: `T=30 ./run fhandler-pty/dup-other.c`
- Printed:

		BUG: the 2nd terminal reads "def" (expected: "abcdef")

## exec() of a Windows program after setsid() fails with EFAULT

- Line 5170, medium, ran on Windows.
- Problem: replace_nat_handles() dereferences cygheap->ctty, which is NULL in a process without a controlling terminal. So setting up the pseudo console crashes inside execve(), which turns that into EFAULT.
- Example: In a terminal with a pseudo console: Python's subprocess.run (["cmd", "/c", "echo two"], start_new_session=True), or setsid() and then execl() of cmd.exe with the terminal as stdin and stdout. Actual: [Errno 14] Bad address: 'cmd'. Expected: cmd runs.
- Fix: Check cygheap->ctty for NULL before using it in replace_nat_handles().
- Run: `T=60 ./run fhandler-pty/setsid.c`
- Printed:

		BUG: exec() of cmd.exe after setsid(): Bad address (expected: no error)

## Slave can't be opened after the process that opened the master exits or execs

- Line 2619, medium, ran on Windows.
- Problem: When the process that called posix_openpt() exits, closes its descriptor or calls exec(), close() ends the control and forwarding threads and marks the handles as gone, even if other processes or the new program still have the master open. After that nobody can open the slave, and the output of Windows programs isn't forwarded anymore.
- Example: Open a master, fork(), let the parent exit, and open ptsname() in the child; or open a master, exec() another program and open the slave there. Actual: ENXIO. Expected: works, as on Linux.
- Fix: When the owner closes the master or execs, and other handles of it remain, let another process that has it open (at the latest when it reads or writes, or in fixup_after_exec()) become master_pid and start the two threads.
- Run: `T=30 ./run fhandler-pty/opener.c`
- Printed:

		BUG: open() of the slave after the opener of the master has ended: No such device or address; after it has called exec(): No such device or address (expected: no error)

## Type-ahead before or during a Windows program ends in "TP_NUM_C_BUFS too small"

- Line 4888, medium, ran on Windows.
- Problem: transfer_input() takes a new temporary buffer in every round of its loops (lines 4854 and 4888) if the code pages differ. Only 50 are available per thread, so after 49 rounds the process dies with a fatal error. One round handles one message, i.e. a typed line or 32 bytes in raw mode, or about 1000 typed characters with a pseudo console.
- Example: Without a pseudo console, after `chcp 1252`, in raw mode (bash): paste 3000 bytes and start `cmd /c echo hello`. Actual: the program doesn't start, and about half of the input is gone. Expected: hello. With a pseudo console: type or paste 50000 characters while `ping` runs; when it ends, all of them are lost with the same error.
- Fix: Call tp.c_get() for mbbuf once, before the loops.
- Run: `T=60 ./run fhandler-pty/transfer.c`
- Printed:

		BUG: `cmd /c echo hello` ends with status 0x1, and the output has "fatal error - Internal error: TP_NUM_C_BUFS too small: 50" (expected: 0, and no error)

## Output of Windows programs with many non-ASCII characters gets lost without pseudo console

- Line 646, medium, ran on Windows.
- Problem: convert_mb_str() converts up to 32 KB at once into a buffer of 32 KB, but UTF-8 needs 2 or 3 bytes for a character that has 1 or 2 in the console's code page. Then WideCharToMultiByte() fails and returns 0, and the whole piece of output is thrown away without an error.
- Example: CYGWIN=disable_pcon, or a terminal that doesn't answer ESC[6n: `cmd /c "chcp 1252 > nul & type accents.txt"` with a file of 20000 bytes 0xE9. Actual: 80 characters arrive. Expected: 20000. A program that writes 16384 such bytes at once works, with 16385 nothing arrives.
- Fix: Let pty_master_fwd_thread() read at most NT_MAX_PATH / 3 bytes at a time if it has to convert, or use a larger target buffer (w_get() has 64 KB, and a third of that is enough).
- Run: `T=60 ./run fhandler-pty/codepage.c`
- Printed:

		BUG: 80 of 20000 characters of `type accents.txt` arrive (expected: all)

## Terminal hangs if a key is typed while the first Windows program starts

- Line 4611, medium, ran on Windows.
- Problem: Before the first Windows program in a terminal starts, term_has_pcon_cap() writes ESC[6n to the output pipe while it holds input_mutex. If the pipe is full, that waits until the terminal reads. If the terminal writes a key first, master::write() waits for input_mutex, and neither can go on. Lines 464 and 4102 do the same later.
- Example: A program fills the output pipe (128 KB) while the terminal is busy, and then starts `cmd /c echo two`, the first Windows program there. The terminal sends a key before it reads. Actual: write() never returns, and SIGKILL doesn't end the terminal. Expected: write() returns.
- Fix: Wait for space in the output pipe before taking input_mutex, and only write ESC[6n under the mutex if it fits.
- Run: `T=60 ./run fhandler-pty/first-native.c`
- Printed:

		BUG: the terminal's write() of a key hangs (expected: returns), and SIGKILL doesn't end it

## Nonblocking write() to a master hangs if a Windows program doesn't read

- Line 859, medium, ran on Windows.
- Problem: Without a pseudo console, accept_input() writes the input for a Windows program to a blocking pipe of 128 KB. When it is full, WriteFile() waits although the master has O_NONBLOCK, and input_mutex stays locked. The process can't be killed until the Windows program reads or ends.
- Example: CYGWIN=disable_pcon, `ping -n 15 127.0.0.1 > nul` runs in the terminal, and the terminal writes lines with O_NONBLOCK. Actual: hangs after 131000 bytes. Expected: EAGAIN.
- Fix: Check space_in_pipe (to_slave_nat) before writing, and return a short count or EAGAIN with O_NONBLOCK. Without it, wait for space without holding input_mutex.
- Run: `T=60 ./run fhandler-pty/nat-full.c`
- Printed:

		BUG: write() with O_NONBLOCK hangs after 131000 bytes (expected: returns, e.g. with EAGAIN)

## read() with VMIN=0 fails with EAGAIN instead of returning 0

- Line 1844, medium, ran on Windows.
- Problem: If VMIN is 0 and no input comes until VTIME is over, or none is there with VTIME = 0, read() on a terminal returns -1 with EAGAIN, as if the descriptor were nonblocking. POSIX and Linux return 0. Many programs take -1 for a real error.
- Example: cfmakeraw(), VMIN = 0, VTIME = 3, read (0, buf, 100) without input. Actual: -1, EAGAIN after 300 ms. Expected: 0.
- Fix: In the WAIT_TIMEOUT case, only set EAGAIN if is_nonblocking(). Otherwise return what has been read, i.e. 0.
- Run: `T=30 ./run fhandler-pty/vmin.c`
- Printed:

		BUG: read() with VMIN=0, VTIME=3: -1, Resource temporarily unavailable; with VMIN=0, VTIME=0: -1 (expected: 0 and 0)

## read() with VMIN>0 and VTIME>0 fails before the first byte comes

- Line 1801, medium, ran on Windows.
- Problem: With VMIN > 0, VTIME is the time between two bytes, and it only starts after the first one. read() on a terminal uses it from the beginning, so it gives up with EAGAIN although it has to wait for the first byte without a limit.
- Example: cfmakeraw(), VMIN = 1, VTIME = 3, read() without input. Actual: -1, EAGAIN after about 300 ms. Expected: waits for the first byte.
- Fix: Start with time_to_wait = INFINITE if vmin > 0, and set it to 100 * vtime after the first bytes have been read.
- Run: `T=30 ./run fhandler-pty/vtime.c`
- Printed:

		BUG: read() without input: Resource temporarily unavailable after 318 ms (expected: waits until the signal after 2000 ms)

## After one Ctrl+D, a nonblocking read() returns 0 forever

- Line 1910, medium, ran on Windows.
- Problem: If O_NONBLOCK is set, slave::read() returns 0 for Ctrl+D without resetting the input event. So one Ctrl+D stays there: each further read() returns 0 again, and poll() always says that there is input. Even a later blocking read(), e.g. that of the shell, gets the end of the file.
- Example: fcntl (0, F_SETFL, O_RDWR | O_NONBLOCK), one Ctrl+D, three read(). Actual: 0 0 0, poll() returns 1, and then a blocking read() returns 0. Expected: 0 -1 -1 (EAGAIN), poll() returns 0, and the blocking read() waits.
- Fix: Call ResetEvent (input_available_event) before this early return, while input_mutex is still held.
- Run: `T=30 ./run fhandler-pty/eof-nonblock.c`
- Printed:

		BUG: read() after one ^D: 0 0 0 (expected: 0 -1 -1), poll(): 1 (expected: 0), then a blocking read() returns 0 (expected: waits)

## tcsetattr (TCSAFLUSH) doesn't discard unread input

- Line 2068, medium, ran on Windows.
- Problem: fhandler_pty_slave::tcsetattr() ignores its first argument. With TCSAFLUSH, the input that hasn't been read yet must be thrown away, which programs rely on, e.g. before they ask for a password or a confirmation. Here they get what was typed before the question.
- Example: Type "abc" and Enter, then tcsetattr (0, TCSAFLUSH, &t), then read(). Actual: read() returns the old line. Expected: it waits for new input.
- Fix: Call tcflush (TCIFLUSH) in fhandler_pty_slave::tcsetattr() if the action is TCSAFLUSH.
- Run: `T=30 ./run fhandler-pty/tcsaflush.c`
- Printed:

		BUG: read() after TCSAFLUSH returns the old input (expected: waits)

## read() in canonical mode returns at most 256 bytes of a longer line

- Line 1918, medium, ran on Windows.
- Problem: slave::read() copies through a buffer of INP_BUFFER_SIZE (256) bytes, and in canonical mode it stops after the first round. So a longer line comes in pieces, although the caller's buffer has room for all of it. Programs that take one read() for one line get wrong lines.
- Example: Type or paste a line of 1001 bytes, then read (0, buf, 4096). Actual: 256. Expected: 1001.
- Fix: In canonical mode, go on with the loop while the caller has room, the last byte read doesn't end the line, and the rest of the message is still in the pipe.
- Run: `T=30 ./run fhandler-pty/long-line.c`
- Printed:

		BUG: read() of a line of 1001 bytes: 256 (expected: 1001)

## After SIGCONT, a background read() steals the input instead of stopping again

- Line 1752, medium, ran on Windows.
- Problem: bg_check() returns bg_signalled after it has sent SIGTTIN or SIGTTOU, and read() (line 1752) and write() (line 1575) treat that like permission. So when the process is continued in the background, the system call goes on. Linux checks again, and the process stops again.
- Example: `cat &`, then `bg`, then type a line for the shell. Actual: the background process reads the line. Expected: it is stopped by SIGTTIN again. In the same way, a background write() with `stty tostop` prints after SIGCONT.
- Fix: After bg_signalled, call the signal handler and then bg_check() again in a loop, as tcsetattr() in winsup/cygwin/termios.cc does, and return EINTR if the handler doesn't restart.
- Run: `T=30 ./run fhandler-pty/background.c`
- Printed:

		BUG: the background process has read 5 bytes (expected: gets stopped again)

## A background process that ignores SIGTTIN steals the input instead of getting EIO

- Line 1751, medium, ran on Windows.
- Problem: If SIGTTIN is ignored or blocked, bg_check() in fhandler/termios.cc (line 265) allows the read(). That is right for SIGTTOU and writing, but a read() from the background must fail with EIO then. So such a process takes the keys that are meant for the foreground program.
- Example: signal (SIGTTIN, SIG_IGN), setpgid (0, 0) in a child, read (0, ...) there while the user types a line. Actual: 5 bytes. Expected: -1, EIO, as POSIX says and Linux does.
- Fix: In fhandler_termios::bg_check() (fhandler/termios.cc), return bg_error with EIO if sig is SIGTTIN and it is ignored or blocked.
- Run: `T=30 ./run fhandler-pty/sigttin.c`
- Printed:

		BUG: read() in the background with SIGTTIN ignored: 5, no error (expected: -1, Input/output error)

## No hangup if a Windows program has inherited a close-on-exec master

- Line 3132, medium, ran on Windows.
- Problem: set_close_on_exec() of ptys only sets a flag and leaves the Windows handles inheritable, so Windows programs inherit masters that have O_CLOEXEC. When the terminal then closes the master, it isn't the last handle, so it neither sends SIGHUP nor wakes up readers. When the Windows program ends, nobody does that either.
- Example: A program opens a master with O_CLOEXEC, starts ping.exe and closes the master, while another process reads the slave. Actual: that read() still waits after 8 s, long after ping has ended. Expected: it returns at once, as it does if the child is a Cygwin program.
- Fix: Make the master's handles non-inheritable before starting a Windows program (at least those of close-on-exec descriptors). Windows programs can't use them anyway.
- Run: `T=60 ./run fhandler-pty/cloexec.c`
- Printed:

		BUG: a program that reads the slave still waits 8017 ms after the master was closed, and the Windows program has ended (expected: 0 ms)

## A signal doesn't interrupt a write() that waits for the terminal

- Line 3992, medium, ran on Windows.
- Problem: The wait in process_opost_output() calls signal handlers, but then always goes on, even if the handler was installed without SA_RESTART. So write() never fails with EINTR, and a program can't use alarm() or a signal to get out of it.
- Example: Ctrl+S, then alarm (1) with a handler without SA_RESTART, and write (1, "hello\n", 6). Actual: still waits 3 s after the signal. Expected: -1, EINTR, as on Linux.
- Fix: Wait with cw_sig_eintr. After WAIT_SIGNALED, if call_signal_handler() says not to restart, return the bytes written so far, or -1 and EINTR if there are none.
- Run: `T=30 ./run fhandler-pty/eintr.c`
- Printed:

		BUG: write() still waits 3 s after the signal (expected: -1, Interrupted system call)

## CreateProcess() without inheritance or with a new console gives the child wrong handles

- Line 533, medium, ran on Windows.
- Problem: In programs started in a terminal, CreateProcessA/W are replaced by functions that always set STARTF_USESTDHANDLES and the standard handles. If bInheritHandles is FALSE, the child gets handle values that don't exist there, so its output is lost. With CREATE_NEW_CONSOLE, the output goes to the terminal instead of into the new console.
- Example: A Cygwin program in a terminal calls CreateProcessA (NULL, "cmd.exe /c echo hi", NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi) with an empty STARTUPINFO. Actual: nothing is printed. Expected: hi, as with TRUE.
- Fix: If the caller didn't set STARTF_USESTDHANDLES, only set the handles if inh is TRUE and the flags have neither CREATE_NEW_CONSOLE nor DETACHED_PROCESS nor CREATE_NO_WINDOW. Otherwise pass the STARTUPINFO on unchanged.
- Run: `T=60 ./run fhandler-pty/createprocess.c`
- Printed:

		BUG: output of a program from CreateProcess (..., TRUE, ...): arrives, FALSE: lost (expected: both arrive)

## Two threads that run Windows programs at once kill each other's pseudo console

- Line 4122, medium, ran on Windows.
- Problem: If a thread uses spawnlp (`_P_WAIT`, ...) while another thread of the same process has a Windows program running, setup_pseudoconsole() calls FreeConsole() and attaches to the owner of the pseudo console, which is the process itself. That fails, so the process is without a console. The second program's output is lost, and the cleanup closes the pseudo console of the first one, which Windows then ends.
- Example: Thread 1: spawnlp (`_P_WAIT`, "cmd", "cmd", "/c", "ping -n 5 127.0.0.1 > nul& echo one", NULL); a second later thread 2: the same with "echo two". Actual: neither one nor two appears, and the first returns 2. Expected: both appear, status 0. Without a pseudo console it works.
- Fix: Don't detach and attach if the process itself owns the pseudo console, and count its users in the process, so that only the last one closes it. hpcon must also be initialized with NULL before the goto skip_create.
- Run: `T=60 ./run fhandler-pty/two-threads.c`
- Printed:

		BUG: the 1st program's output is lost, its status is 0x2; the 2nd program's output is lost (expected: both arrive, status 0)

## ioctl (fd, TIOCSPGRP, &pgid) takes the pointer itself as the process group

- Line 2143, medium, ran on Windows.
- Problem: On Linux and the BSDs, TIOCSPGRP gets a pointer to a pid_t. The slave here, and the master in line 3090, cast the pointer itself to pid_t. So the call fails with EINVAL or sets a wrong foreground group. TIOCGPGRP does use a pointer.
- Example: pid_t g = getpgrp (); ioctl (0, TIOCSPGRP, &g). Actual: -1, EINVAL. Expected: 0.
- Fix: Use tcsetpgrp (`*(const` pid_t `*)` arg) in both functions.
- Run: `T=30 ./run fhandler-pty/tiocspgrp.c`
- Printed:

		BUG: ioctl (0, TIOCSPGRP, &pgid): -1, Invalid argument, foreground group unchanged (expected: 0, and unchanged)

## tcflush() hangs after tcflow (TCIOFF)

- Line 1770, medium, ran on Windows.
- Problem: tcflush (fd, TCIFLUSH) is implemented with read (NULL), and read() first waits until the input isn't stopped anymore. So after tcflow (fd, TCIOFF), the flush waits until another process calls tcflow (TCION).
- Example: tcflow (0, TCIOFF); tcflush (0, TCIFLUSH). Actual: hangs. Expected: returns 0.
- Fix: Only wait for input_stopped if ptr isn't NULL, i.e. not in tcflush(). The same goes for the EAGAIN with O_NONBLOCK in line 1762.
- Run: `T=30 ./run fhandler-pty/tcioff.c`
- Printed:

		BUG: tcflush() after tcflow (TCIOFF) hangs (expected: returns)

## chmod() and chown() of a terminal fail with ENOENT until somebody opens it

- Line 2316, medium, ran on Windows.
- Problem: fch_open_handles() needs the event "inuse", which only exists while a slave is open. So chmod() and chown() of ptsname() fail if the slave hasn't been opened yet, although ls shows it. Terminals and sshd-like programs do exactly this before they open the slave.
- Example: m = posix_openpt (O_RDWR); grantpt (m); unlockpt (m); chmod (ptsname (m), 0600). Actual: -1, ENOENT. Expected: 0.
- Fix: Treat a missing "inuse" event as all right, and skip it in fch_set_sd(). open() should then create it with the permissions of input_available_event instead of always 0620.
- Run: `T=30 ./run fhandler-pty/chmod.c`
- Printed:

		BUG: chmod(): No such file or directory, chown(): No such file or directory (expected: no error)

## With stty tostop, TIOCGWINSZ and FIONREAD stop a background process

- Line 2114, medium, ran on Windows.
- Problem: fhandler_pty_slave::ioctl() raises SIGTTOU for every ioctl from the background if TOSTOP is set, even for those that only ask for something. Linux only does that for what changes the terminal. It also ignores whether the signal is blocked.
- Example: `stty tostop`, then a background job calls ioctl (0, TIOCGWINSZ, &w), e.g. to find out the width for its output to a file. Actual: the job is stopped. Expected: 0.
- Fix: Remove this block, and use bg_check (-SIGTTOU) only for the ioctls that change the terminal, such as TCXONC, TCFLSH and TIOCSPGRP.
- Run: `T=30 ./run fhandler-pty/tostop.c`
- Printed:

		BUG: TIOCGWINSZ in the background stops the process (expected: returns 0)

## Duplicated master descriptors don't share the half-typed line and the packet mode

- Line 3068, low, ran on Windows.
- Problem: The line being typed (readahead) and pktmode are members of each descriptor's fhandler instead of the terminal. After dup(), each descriptor has its own. What was written through one is missing from the line that is finished through the other, and TIOCPKT only works for the descriptor it was called with.
- Example: d = dup (m); write (m, "abc", 3); write (d, "def\n", 4); read the slave. Actual: "def". Expected: "abcdef". ioctl (d, TIOCPKT, &one), then read (m): the first byte is data, not 0.
- Fix: Keep the readahead buffer and pktmode of a master in its archetype, or in the shared tty for pktmode.
- Run: `T=30 ./run fhandler-pty/dup.c`
- Printed:

		BUG: the slave reads "def" (expected: "abcdef"), first byte in packet mode: 90 (expected: 0)

## A terminal process with its own console ends up in its parent's console

- Line 5113, low, ran on Windows.
- Problem: attach_console_temporarily() plans to go back to the console of the parent process, not to the one that the process had. So a terminal emulator that has a console of its own loses it at the first key or output of a Windows program without a pseudo console. If nobody else is attached, its console window disappears.
- Example: FreeConsole(); AllocConsole(); then run a Windows program in a new pty with CYGWIN=disable_pcon and write a key. Actual: GetConsoleWindow() is then the parent's window. Expected: the same window as before.
- Fix: Take over upstream's commit c49a076dbcae, which goes back to a process in the own console.
- Run: `T=60 ./run fhandler-pty/console.c`
- Printed:

		BUG: the terminal's console window is 0x30388, and 0x10330 after a key for a Windows program (expected: the same)

## More than 64 KB of type-ahead comes out in the wrong order

- Line 3374, low, ran on Windows.
- Problem: After a Windows program without a pseudo console ends, the terminal's thread reads the input that it left over, processes it and appends it to the same pipe again. It only reads 64 KB, not 128 KB as the comment says. So the rest, which was typed later, comes first.
- Example: CYGWIN=disable_pcon, paste 6000 numbered lines (66000 bytes) while `ping` runs, then read them after it has ended. Actual: the first complete line is number 5958. Expected: 0.
- Fix: Read everything that is in the pipe (two buffers from w_get()) before line_edit() writes any of it back.
- Run: `T=60 ./run fhandler-pty/order.c`
- Printed:

		BUG: 66000 of 66000 bytes arrive, and the first line in them is "line 05958" (expected: "line 00000")

## FIONREAD counts only the first line or key, and no echo

- Line 2148, low, ran on Windows.
- Problem: The pipes to and from the slave transfer messages, and bytes_available() returns the size of the first one. FIONREAD returns that number, so it is too small if several lines or keys are waiting. On a master (line 3095), it also ignores the echo that is waiting, and returns 0.
- Example: Type "abc", Enter, "defg", Enter, then ioctl (0, FIONREAD, &n). Actual: 4. Expected: 9. Three keys in raw mode: 1 instead of 3. On the master, with only an echo waiting: 0 instead of 11.
- Fix: For FIONREAD, use the total number of bytes from PeekNamedPipe() (navail), and for the master add that of echo_r.
- Run: `T=30 ./run fhandler-pty/fionread.c`
- Printed:

		BUG: FIONREAD, slave: 4 for 2 lines (expected: 9), 1 for 3 keys in raw mode (expected: 3); master with an echo: 0 (expected: 11)

## read() on a master can say EIO although the last output is still there

- Line 941, low, ran on Windows.
- Problem: process_slave_output() first looks for output and then whether the slave is still open. If the last slave writes and closes between these two checks, read() returns EIO, although the output is in the pipe. A program that stops at EIO, as usual, loses it.
- Example: One process is in read() of the master while another one opens the slave, writes a byte and closes it at once. Actual: EIO in about 10 % of the rounds, and the next read() returns the byte. Expected: the byte first. With the normal end of a process it didn't happen in 2200 rounds.
- Fix: If hit_eof() is true, call bytes_available() for both pipes once more, and only return EIO if they are still empty.
- Run: `T=60 ./run fhandler-pty/eio.c`
- Printed:

		BUG: read() said EIO (the end) 361 times in 3211 rounds although there was still output (expected: almost never, Linux: 0.02 %)

## read() on a slave after the hangup fails with EIO instead of returning 0

- Line 1905, low, ran on Windows.
- Problem: After the master has been closed, every read() on the slave returns -1 with EIO. On Linux and by POSIX, read() on a terminal that was hung up returns 0, the end of the file. Programs report an error instead of ending normally.
- Example: openpty (&m, &s, ...); close (m); read (s, &c, 1). Actual: -1, EIO. Expected: 0.
- Fix: Return totalread, i.e. 0, if bytes_available() fails because the pipe is broken (ERROR_BROKEN_PIPE).
- Run: `T=30 ./run fhandler-pty/hangup.c`
- Printed:

		BUG: read() after the hangup: -1, Input/output error (expected: 0)

## tcsetpgrp() leaks a handle when it takes the terminal from a Windows program

- Line 5056, low, ran on Windows.
- Problem: setpgid_aux() gets a handle of the pseudo console's input from the process that owns it, and never closes it. So a shell leaks one handle each time it takes the terminal back from a running Windows program.
- Example: In a shell-like program with a Windows program as a job in a pseudo console: 50 times tcsetpgrp() to itself and back to the job (Ctrl+Z and fg). Actual: 50 more handles. Expected: none.
- Fix: Call CloseHandle (from) after transfer_input() in the branch that got it from get_handle_from_process().
- Run: `T=60 ./run fhandler-pty/leak.c`
- Printed:

		BUG: the shell has 162 handles, and 212 after 50 times tcsetpgrp() to itself and back (expected: the same)

## Windows programs in a terminal of size 0x0 print "CreatePseudoConsole() failed"

- Line 4137, low, ran on Windows.
- Problem: If the terminal's size is 0x0, CreatePseudoConsole() fails with an invalid argument. setup_pseudoconsole() then prints an error message into the output of the program, and goes on without a pseudo console.
- Example: ioctl (master, TIOCSWINSZ, &size) with zeros, which sshd does for `ssh -tt` without a terminal, then `cmd /c echo one` on the slave. Actual: the output begins with a line about the failure. Expected: only "one".
- Fix: Use 80 columns and 25 rows for a pseudo console if the terminal's are 0, here and in resize_pseudo_console().
- Run: `T=60 ./run fhandler-pty/winsize.c`
- Printed:

		BUG: the output has the line "CreatePseudoConsole() failed. 00000000 80070057" (expected: nothing like that)

## tcgetsid() of a master fails with ENOTTY

- Line 3086, low, ran on Windows.
- Problem: Only tcgetpgrp() has a version for masters. tcgetsid() uses that of fhandler/termios.cc, which only works if the terminal is the caller's controlling terminal. So a terminal emulator can't ask for the session on its pty.
- Example: pid = forkpty (&m, ...); tcgetsid (m) in the parent. Actual: -1, ENOTTY. Expected: pid, as on Linux.
- Fix: Add fhandler_pty_master::tcgetsid(), which returns get_ttyp ()->getsid (), or ENOTTY if that is 0.
- Run: `T=30 ./run fhandler-pty/tcgetsid.c`
- Printed:

		BUG: tcgetsid (master): -1, Inappropriate ioctl for device (expected: 1102)

## Windows programs don't start if Cygwin's directory has a very long name

- Line 4193, low, ran on Windows.
- Problem: setup_pseudoconsole() builds the command line of cygwin-console-helper.exe in an array of 260 characters without checking the length. The path, its prefix and three handle values need about 90 characters more than the name of Cygwin's bin directory, so a name of more than about 170 characters overwrites the stack.
- Example: A Cygwin whose bin directory has a name of 206 characters as a POSIX path, 227 as a Windows path; `cmd.exe /c echo one` in a terminal with a pseudo console. Actual: "cmd.exe: Bad address". Expected: one. With 207 characters it still worked by luck.
- Fix: Use tmp_pathbuf::w_get() for cmd, which has room for 32768 characters.
- Run: `T=20 ./run fhandler-pty/terminal.c 1 'echo THE END'; T=60 ./run fhandler-pty/long-root.sh`
- Printed:

		BUG: cmd.exe doesn't start (Bad address) in a Cygwin whose bin directory has a name of 206 characters (expected: prints one)

## What else was checked

I read all of pty.cc, and ran a program for every bug above with the unchanged DLL; where Linux can show the right result, I ran the program there, too. git blame shows that all of the code behind them is upstream's, and upstream's main of today has only fixed the one about the parent's console. Suspicions that turned out to be wrong include a double close after a failed open(), the errno of write() after a hangup, a pipe_sw_mutex that chmod() leaves too strict, and lost bytes when a signal interrupts read() with VMIN > 1. I left out that an echo overtakes earlier output, because a comment says that this is on purpose, and I didn't check whether console.cc also goes on reading after SIGTTIN and SIGCONT.
