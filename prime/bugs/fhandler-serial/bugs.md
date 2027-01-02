# Bugs found in winsup/cygwin/fhandler/serial.cc

[README.md](../README.md) explains this.

## Leaving read() or write() with siglongjmp() lets Windows overwrite the program's stack later

- Line 101, high, ran on Windows.
- Problem: raw_read() and raw_write() (line 208) keep the OVERLAPPED struct on the stack and wait with cygwait(), which calls signal handlers itself before the I/O is cancelled. If a handler calls siglongjmp(), the request stays pending, so Windows later writes its status into stack memory that belongs to another function by then. The abandoned read also takes the next input and writes it into the old buffer.
- Example: A SIGALRM handler leaves read(fd, buf, 64) with siglongjmp() after 1 s, then "hello" arrives. Actual: 12 bytes of a local array of the next function change, and the old buffer gets "h". Expected: nothing changes. longjmpw.c shows the same for write().
- Fix: Wait with cw_cancel | cw_sig_eintr, cancel the I/O and wait for GetOverlappedResult(), and only then call `_my_tls.call_signal_handler()`. Tried in a changed DLL, and it works for both functions.
- Run: `./run fhandler-serial/longjmp.c`
- Printed:

		BUG: 12 bytes of a local array of the next function have changed (expected: 0)

## read() doesn't return when a signal arrives, or returns 0 and loses input

- Line 147, high, ran on Windows.
- Problem: After a signal, raw_read() calls CancelIo(), and GetOverlappedResult() then fails with ERROR_OPERATION_ABORTED, so the code that sets EINTR is never reached. With VMIN > 0 and VTIME 0, read() just starts again. Otherwise it returns 0, like end of file, and bytes that the cancelled request had already received are lost.
- Example: VMIN 1, VTIME 0, alarm(1) with a handler without SA_RESTART, then read(). Actual: read() waits until a byte arrives, possibly forever. Expected: -1 with EINTR after 1 s. With VMIN 5, VTIME 20 and "abc" received before the signal, it returns 0 instead of 3. read() also returns 0 if another thread calls tcflush(fd, TCIFLUSH) (flush.c).
- Fix: After a signal, treat ERROR_OPERATION_ABORTED as 0 bytes, and return tot or EINTR; after another abort, read again. To lose no data, always set port timeouts that end ReadFile() at the first byte (MAXDWORD, MAXDWORD, MAXDWORD - 1), and do VTIME with the timeout of cygwait(). (Tried.)
- Run: `./run fhandler-serial/eintr.c`
- Printed:

		BUG: VMIN 1, VTIME 0, SIGALRM after 1 s: read() = 1 after 4.1 s (expected: -1, EINTR after 1 s)

## On a newly opened port, read() waits for a full buffer, or returns 0 at once

- Line 28, high, ran on Windows.
- Problem: The constructor sets VMIN and VTIME to 0, while open() (line 264) sets no Windows timeouts at all, so ReadFile() waits until the whole buffer is full. If a program then only changes the speed with tcgetattr() and tcsetattr(), the 0/0 becomes "don't wait", and read() returns 0, like end of file. Linux starts with VMIN 1.
- Example: open("/dev/ttyS1"), "hello\n" arrives, read(fd, buf, 100). Actual: it waits until 100 bytes have arrived. Expected: it returns what is there. After tcgetattr(), cfsetispeed(), cfsetospeed() and tcsetattr(), the same read() returns 0 immediately instead of waiting; cfmakeraw() doesn't help, because Cygwin's doesn't set VMIN.
- Fix: Start with `vmin_` = 1, and let open() set the same timeouts as tcsetattr() does for VMIN 1 and VTIME 0. (Tried.)
- Run: `./run fhandler-serial/fresh.c`
- Printed:

		BUG: "hello\n" arrives after 0.5 s: read(100) = 100 after 4.0 s (expected: 1 to 6 after 0.5 s)

## A nonblocking write() waits until everything is sent, possibly forever

- Line 225, high, ran on Windows.
- Problem: With O_NONBLOCK, raw_write() skips cygwait(), but then calls GetOverlappedResult() with bWait = TRUE, which waits until all bytes are sent. If flow control has stopped the output, that can take forever, and signal handlers can't interrupt it. poll() still reports POLLOUT.
- Example: O_NONBLOCK is set, the output is stopped (tcflow() with TCOOFF, as after XOFF or without CTS), then write(fd, buf, 20000). Actual: it returns 20000 only after the output goes on, 4.7 s here. Expected: at once, with fewer bytes or EAGAIN.
- Fix: In nonblocking mode, copy up to 4096 bytes into a buffer of the fhandler, leave that overlapped write running, and return their number; later calls return EAGAIN while it isn't finished. select_write() then has to wait for its event, and tcdrain() and close() for its end.
- Run: `./run fhandler-serial/nbwrite.c`
- Printed:

		BUG: O_NONBLOCK, output stopped for 3 s: write(20000) = 20000 after 4.7 s (expected: at once, -1, EAGAIN or fewer bytes)

## With ICANON, read() returns 0 at once instead of waiting for input

- Line 879, high, ran on Windows.
- Problem: Cygwin has no line mode for serial ports, and tcsetattr() replaces it with VMIN 0 and VTIME 0. That means "never wait", so read() returns 0 whenever no input is there. Programs take that for end of file, or loop with full CPU load.
- Example: The canonical example of the Serial Programming HOWTO: set ICANON, then read(fd, buf, 255). Actual: 0 immediately. Expected: it waits for input.
- Fix: Use `vmin_` = 1 and `vtime_` = 0 for ICANON, so that read() waits for at least one byte. (Tried.)
- Run: `./run fhandler-serial/icanon.c`
- Printed:

		BUG: ICANON, "hello\n" arrives after 1 s: read() = 0 after 0.0 s (expected: 1 to 6 after 1 s)

## With VMIN and VTIME both set, read() doesn't return after VMIN bytes

- Line 83, medium, ran on Windows.
- Problem: If fewer than VMIN bytes are queued, raw_read() passes the size of the whole buffer to ReadFile(), with VTIME as the timeout between two bytes. So read() only returns when the buffer is full or the line was silent for VTIME. POSIX says that it returns as soon as VMIN bytes are there.
- Example: VMIN 1, VTIME 5, one byte arrives every 0.2 s, read(fd, buf, 100). Actual: it returns 20 bytes after 4.5 s, when the sender has stopped. Expected: 1 byte immediately. A single byte is also delayed by VTIME.
- Fix: Let ReadFile() return at the first byte, loop until minchars bytes are there, and use VTIME as the timeout of cygwait() after the first byte. Or, as a smaller change, set bytes_to_read = minchars if VTIME is set and the queue has fewer bytes.
- Run: `./run fhandler-serial/vtime.c`
- Printed:

		BUG: VMIN 1, VTIME 5, 1 byte arrives each 0.2 s: read(100) = 20 after 4.5 s (expected: 1 at once)

## write() fails with EINTR although part of the data was sent

- Line 212, medium, ran on Windows.
- Problem: If a signal interrupts a waiting write(), raw_write() aborts the request and always returns -1 with EINTR, no matter how much was already transmitted. A program that repeats the write sends these bytes twice. Linux and POSIX return the number of bytes sent.
- Example: write(fd, buf, 40000), the output gets stopped after some 100 bytes, then SIGALRM without SA_RESTART. Actual: -1, EINTR, while the other side got 826 bytes. Expected: 826.
- Fix: Before cancelling, read cbOutQue with ClearCommError(), then return len - cbOutQue if that is above 0, else EINTR. The driver itself reports 0 bytes for a cancelled write. Tried in a changed DLL, and the count was right.
- Run: `./run fhandler-serial/partial.c`
- Printed:

		BUG: output stopped, then SIGALRM: write(40000) = -1, Interrupted system call, but the other side got 826 bytes (expected: the number of bytes that were sent)

## A receive error, such as a full input buffer, makes a waiting write() fail with EACCES

- Line 812, medium, ran on Windows.
- Problem: tcsetattr() sets fAbortOnError, so the driver aborts all requests, also writes, when a receive error happens. raw_write() only handles that if WriteFile() fails at once, not if the waiting request is aborted: it returns -1 with "Permission denied", and the rest isn't sent. The next read() fails with EIO although data is there (a FIXME in raw_read() asks whether it should).
- Example: write(fd, buf, 1000) waits because of flow control, while 5000 bytes arrive. Actual: write() = -1, EACCES, then read() = -1, EIO. Expected: write() = 1000, and read() returns the bytes that fit. By the Windows documentation, parity and framing errors do the same.
- Fix: Set fAbortOnError to FALSE here and in open() (line 301), and ignore io_err in raw_read(). (Tried.)
- Run: `./run fhandler-serial/abort.c`
- Printed:

		BUG: 5000 bytes arrive during write(1000): write() = -1, Permission denied (expected: 1000)

## ioctl(TIOCMSET) silently turns off CRTSCTS flow control

- Line 408, medium, ran on Windows.
- Problem: switch_modem_lines() sets fRtsControl to RTS_CONTROL_ENABLE or RTS_CONTROL_DISABLE even if it was RTS_CONTROL_HANDSHAKE. So RTS no longer follows the input buffer, and input can get lost. tcgetattr() then no longer reports CRTSCTS, so the next tcsetattr() turns off the CTS side, too.
- Example: Set CRTSCTS, then ioctl(TIOCMGET, &m) and ioctl(TIOCMSET, &m), as programs do to change only DTR. Actual: CRTSCTS is off. Expected: it stays on.
- Fix: Don't change fRtsControl if it is RTS_CONTROL_HANDSHAKE. (Tried.)
- Run: `./run fhandler-serial/crtscts.c`
- Printed:

		BUG: CRTSCTS is 1, after TIOCMGET and TIOCMSET with the same lines: 0 (expected: 1)

## Cygwin programs fail if a Windows program gives them a COM port as stdin or stdout

- Line 244, medium, ran on Windows.
- Problem: init() ignores the handle that it gets and opens the port again. Windows refuses that, because COM ports can only be open once, so the program ends with a fatal error. It also passes `GENERIC_*` access bits as open() flags, which means O_RDONLY, and dtable.cc always takes the port for COM1 (a FIXME there), so with another port it opens COM1 for reading.
- Example: In cmd.exe: echo.exe hi > COM1. Actual: "fatal error - couldn't initialize fd 1 for /dev/com1". With > COM2: "write error", and cat.exe < COM2 reads from COM1. Expected: they use the given port.
- Fix: Let init() set the port timeouts and the event mask on the given handle, then call fhandler_base::init (f, a, bin). Tried in a changed DLL, and both commands work.
- Run: `./run fhandler-serial/redir.sh`
- Printed:

		BUG: echo.exe hi > COM1: 0 [main] echo 1032 C:\b\fhandler-serial\bin\echo.exe: *** fatal error - couldn't initialize fd 1 for /dev/com1 (expected: no error)

## tcsetattr() turns DTR and RTS on again after the program has turned them off

- Line 798, medium, ran on Windows.
- Problem: Every tcsetattr() sets DTR_CONTROL_ENABLE, RTS_CONTROL_ENABLE and SETDTR, whatever TIOCMBIC or TIOCMSET did before. On Linux, tcsetattr() leaves these lines alone, except when the speed changes to or from B0. Programs use the lines to reset or select a device, so changing the speed resets it or ends that state.
- Example: ioctl(TIOCMBIC, DTR | RTS), then tcsetattr() with a new speed, then TIOCMGET. Actual: DTR 1, RTS 1. Expected: 0, 0.
- Fix: Keep fDtrControl and fRtsControl of the old DCB unless CRTSCTS or CRTSXOFF changes, and only call SETDTR if the previous speed was B0. Turn both lines on in open() instead.
- Run: `./run fhandler-serial/lines.c`
- Printed:

		BUG: TIOCMBIC: DTR 0 RTS 0, then a new speed: DTR 1 RTS 1 (expected: still 0 0)

## VMIN and VTIME aren't shared with duplicates of the descriptor and child processes

- Line 884, medium, ran on Windows.
- Problem: `vmin_` and `vtime_` are members of the fhandler, so dup() and fork() copy them, while all other settings and the Windows timeouts belong to the port. After tcsetattr() through one copy, the others read with the old VMIN, and their tcgetattr() reports old values. If they write these back, the port gets the old values.
- Example: In a shell with the port as descriptor 3, where VMIN is 0: "stty raw min 1 <&3", then "stty 115200 <&3", then read from it (the program does the same with fork()). Actual: read() returns 0 at once. Expected: it waits for input. After VMIN was set to 5 through a dup(), read() on the original returns after 1 byte.
- Fix: Encode both values in the port's COMMTIMEOUTS, which the driver shares, e.g. in ReadTotalTimeoutConstant, and get them with GetCommTimeouts() in tcgetattr() and raw_read().
- Run: `./run fhandler-serial/dup.c`
- Printed:

		BUG: VMIN set to 1 by a child, then only the speed changed: read() = 0 (expected: 4)

## Output is changed in raw mode: ONLCR works although OPOST is off

- Line 826, medium, ran on Windows.
- Problem: tcsetattr() turns on the conversion of \n to \r\n if ONLCR is set, without looking at OPOST. cfmakeraw() and "stty raw" only clear OPOST and leave ONLCR on, so binary data gets extra 0x0d bytes. POSIX says that nothing is changed without OPOST.
- Example: c_oflag = ONLCR, as after cfmakeraw() on the settings of a normal terminal, then write(fd, "a\nb", 3). Actual: the other side gets 61 0d 0a 62. Expected: 61 0a 62.
- Fix: Only convert if both OPOST and ONLCR are set, and report both in tcgetattr() (line 1119). (Tried.)
- Run: `./run fhandler-serial/onlcr.c`
- Printed:

		BUG: ONLCR without OPOST, write("a\nb"): the other side got 4 bytes: 61 0d 0a 62 (expected: 61 0a 62)

## With IGNCR, read() hangs after a carriage return, and doesn't remove lone ones

- Line 825, medium, ran on Windows.
- Problem: IGNCR only turns on the text mode of fhandler_base::read(), which changes \r\n to \n. If the input ends with \r, it waits for another byte, and a \r without \n stays. In nonblocking mode, that extra read fails, base.cc doesn't notice it because c1len is unsigned, and an uninitialized byte can show up as input (seen once in an earlier test as an extra 00).
- Example: c_iflag = IGNCR, VMIN 1, "ab\r" has arrived, read(fd, buf, 100). Actual: it waits until another byte arrives, then returns 61 62 0d. Expected: 61 62 at once, as IGNCR drops every \r.
- Fix: Keep the port in binary mode for reading, remember IGNCR in the fhandler, and remove every \r in raw_read(), which reads again if nothing is left. In base.cc, compare (ssize_t) c1len with 0.
- Run: `./run fhandler-serial/igncr.c`
- Printed:

		BUG: IGNCR, "ab\r" is there: read() returned after 2.0 s (expected: at once)

## tcgetattr() fails with EINVAL if the port has a speed without a B constant

- Line 1024, medium, ran on Windows.
- Problem: Windows keeps the speed that the last program has set. If it isn't in the list, such as 14400, or 250000 and 74880 with USB adapters, tcgetattr() fails. Programs and stty call it first, so they give up and can't even set a normal speed. On Linux, it always succeeds.
- Example: A Windows program sets COM2 to 14400 and closes it, then tcgetattr() on /dev/ttyS1. Actual: -1, EINVAL. Expected: 0.
- Fix: Return the number itself (state.BaudRate) as c_ispeed and c_ospeed instead of failing, and let tcsetattr() accept the current number unchanged.
- Run: `./run fhandler-serial/baud.c`
- Printed:

		BUG: (GetCommState 1 SetCommState 1) speed 14400: tcgetattr() = -1, Invalid argument (expected: 0)

## Turning CRTSCTS off leaves half of the hardware flow control on

- Line 1100, low, ran on Windows.
- Problem: With CRTSCTS, tcgetattr() also reports Cygwin's own flag CRTSXOFF, which the program never set. If the program then clears only CRTSCTS, tcsetattr() (line 793) still sets RTS_CONTROL_HANDSHAKE because of CRTSXOFF. So the driver goes on controlling RTS.
- Example: tcsetattr() with CRTSCTS, tcgetattr(), c_cflag &= ~CRTSCTS, tcsetattr(), tcgetattr(). Actual: c_cflag is 0x4830, with CRTSXOFF. Expected: 0x830, as before.
- Fix: Report CRTSXOFF only if fOutxCtsFlow is off ("else if" in line 1100). (Tried.)
- Run: `./run fhandler-serial/crtsxoff.c`
- Printed:

		BUG: c_cflag is 830, after CRTSCTS was on and off again: 4830 (expected: the same)

## tcflow(), tcdrain(), tcgetattr() and others fail without setting errno

- Line 379, low, ran on Windows.
- Problem: tcflow(), tcdrain(), tcsendbreak(), tcgetattr(), and tcsetattr() if GetCommState() fails, return -1 without setting errno, so programs print "Success" or an old error. tcsetattr() also accepts an invalid action. tcdrain() always fails on a port opened with O_RDONLY, because FlushFileBuffers() needs write access.
- Example: tcflow(fd, 99): -1 with errno 0, expected EINVAL. tcsetattr(fd, 99, &t): 0, expected -1 with EINVAL. tcdrain() with O_RDONLY: -1 with errno 0, expected 0.
- Fix: Call `__seterrno()` before each of these "return -1", and set EINVAL for invalid actions in tcflow() and tcsetattr(). Let tcdrain() return 0 if the descriptor is O_RDONLY.
- Run: `./run fhandler-serial/errno.c`
- Printed:

		BUG: tcflow (fd, 99) = -1, errno 0 (expected: -1, 22)

## tcsetattr() refuses CS5 with CSTOPB

- Line 712, low, ran on Windows.
- Problem: CSTOPB always becomes TWOSTOPBITS, but Windows only allows 1 or 1.5 stop bits with 5 data bits. So SetCommState() fails, and none of the DCB settings are applied. On Linux, CS5 with CSTOPB means 1.5 stop bits, which teletypes use.
- Example: c_cflag with CS5 | CSTOPB, tcsetattr(). Actual: -1, EINVAL. Expected: 0.
- Fix: Use ONE5STOPBITS if ByteSize is 5, and report CSTOPB for it in tcgetattr() (line 1056). Setting it was tried in a changed DLL, and it works.
- Run: `./run fhandler-serial/cs5.c`
- Printed:

		BUG: tcsetattr() with CS5 | CSTOPB = -1, Invalid argument (expected: 0, with 1.5 stop bits)

## A thread cancelled in read() or write() leaks an event handle

- Line 132, low, ran on Windows.
- Problem: raw_read() and raw_write() (line 219) call pthread::static_cancel_self(), which never returns, without closing the event that they created. Each cancelled thread leaves one handle open until the process ends.
- Example: 100 times pthread_create() of a thread that waits in read() on the port, then pthread_cancel() and pthread_join(). Actual: 100 more open handles. Expected: 0.
- Fix: Close the event before static_cancel_self() in both functions. Tried in a changed DLL for read(), and it works.
- Run: `./run fhandler-serial/cancel.c`
- Printed:

		BUG: 100 threads cancelled in read(): 100 more handles (expected: 0)

## What else was checked

I read all of serial.cc with its callers, and ran a program for every bug on COM1 and COM2 with the unchanged DLL; where a pty can show what is right, I checked that on Linux, too. By their code, the read bugs with signals, new ports, ICANON and VTIME date from the rewrite of raw_read() in March 2020 (292959959959). Large read buffers turned out to work, and I left out FIONREAD (ENOTSUP), because termios.h documents that TIOCINQ replaces it. I couldn't settle whether input gets lost without CLOCAL if DSR is off (fDsrSensitivity), because I expect the VM's ports to always have DSR on, nor how ports of USB drivers behave.
