# Bugs found in winsup/cygwin/syslog.cc

[README.md](../README.md) explains this.

## syslog() kills the program with SIGPIPE after a restart of a syslogd that uses a stream socket

- Line 279, high, ran on Windows.
- Problem: try_connect_syslogd() sends with writev(), which raises SIGPIPE when the peer of a stream socket is gone. The code after it that reconnects is only reached if the program ignores SIGPIPE. Every running program that logs and has not changed SIGPIPE dies soon after syslogd restarts.
- Example: /dev/log is a stream socket. The program calls syslog(), syslogd is restarted, and the program calls syslog() twice more. Actual: the second call kills it with SIGPIPE. Expected: it goes on, and the new syslogd gets the messages (glibc sends with MSG_NOSIGNAL and reconnects).
- Fix: Send with cygwin_sendmsg (syslogd_sock, &msg, MSG_NOSIGNAL) instead of writev(), in both places. A trial DLL with that passed the test; the first message after the restart still gets lost, because TCP accepts it.
- Run: `./run syslog/sigpipe.c`
- Printed:

		BUG: after a restart of syslogd, the program that called syslog() was killed by signal 13 (Broken pipe), expected status 0

## After a restart of a syslogd with a datagram socket, running programs lose all messages silently

- Line 283, high, ran on Windows.
- Problem: A datagram /dev/log is a UDP socket, and a restarted syslogd gets another port. The program's socket stays connected to the old port, where sending always succeeds, and the code only reconnects stream sockets. So every later message vanishes, without the fallback to the Windows event log, until the program ends or calls closelog().
- Example: syslog (LOG_INFO, "before"); syslogd closes its datagram socket and binds a new one to /dev/log; syslog (LOG_INFO, "after") three times. Actual: the new syslogd gets 0 of 3 messages. Expected: 3, as on Linux.
- Fix: Look at /dev/log again for each message unless the connection is a stream: change `if (syslogd_inited == not_inited)` in try_connect_syslogd() to `if (syslogd_inited != inited_stream)`. A trial DLL with that passed the test.
- Run: `./run syslog/dgram-restart.c`
- Printed:

		BUG: the restarted syslogd got 0 of 3 messages, expected 3

## syslog() crashes if the program has no free descriptor

- Line 138, high, ran on Windows.
- Problem: To measure the message, each syslog() call opens /dev/null with fopen(), and pass_handler::initialize() calls setbuf (`fp_`, NULL) before it checks `fp_` for NULL. With a full descriptor table, fopen() fails and setbuf() writes through the null pointer. So a server that logs that accept() failed with EMFILE crashes at that moment.
- Example: Open files until open() fails with EMFILE, then syslog (LOG_ERR, "can't open: %m"). Actual: SIGSEGV. Expected: the message arrives, since the log socket is already open.
- Fix: Build the message with vasprintf() and remove class pass_handler, which needs no descriptor at all. Only moving the NULL check before setbuf() would stop the crash but still lose the message.
- Run: `./run syslog/emfile.c`
- Printed:

		BUG: without free descriptors, syslog() was killed by signal 11 (Segmentation fault), syslogd got "(nothing)", expected status 0 and the message

## syslog() replaces the "%m" inside "%%m", which garbles the message or crashes

- Line 332, medium, ran on Windows.
- Problem: The loops in vsyslog() that replace %m with the error text look at each '%' alone and don't skip "%%". So "%%max" becomes '%' plus the error text plus "ax". The rest then goes to vfprintf() as a format, where "%D", "%S" etc. use up arguments that belong to other conversions.
- Example: errno = EBUSY; syslog (LOG_INFO, "load %d%%max on %s", 90, "host"). Actual: the format becomes "load %d%Device or resource busyax on %s", and %s reads a wrong pointer: SIGSEGV. Expected: "load 90%max on host".
- Fix: Skip both characters of "%%" in the loops at lines 331 and 345; a trial DLL with that passed the test. Or remove both loops, because newlib's vfprintf() knows %m itself, if errno is set to the value at entry before each call.
- Run: `./run syslog/percent.c`
- Printed:

		BUG: "load %d%%max on %s" was killed by signal 11 (Segmentation fault) and gives "(nothing)", expected "load 90%max on host"

## If no syslogd runs at the first syslog(), the program never uses one that starts later

- Line 267, medium, ran on Windows.
- Problem: If connect_syslogd() fails once, syslogd_inited stays inited_failed for the life of the process, and nobody tries again. closelog() doesn't reset it either, because it only does something if syslogd_sock >= 0. So a service that logs before syslogd has started, or while it restarts, writes to the Windows event log forever.
- Example: syslog() without /dev/log, then start syslogd, then syslog(), closelog(), openlog() and syslog(). Actual: syslogd gets neither of the two later messages. Expected: both, as on Linux, which tries again for each message.
- Fix: Call connect_syslogd() for each message unless syslogd_inited is inited_stream, which a trial DLL showed to work. closelog() should also set not_inited whatever syslogd_sock is.
- Run: `./run syslog/late.c`
- Printed:

		BUG: syslogd got "(nothing)", and after closelog() "(nothing)", expected both messages

## After pthread_cancel() of a thread that waits in syslog(), all other threads hang in syslog()

- Line 266, medium, ran on Windows.
- Problem: try_connect_syslogd() holds the muto try_connect_guard while it calls connect() and writev(), which are cancellation points. If the thread is cancelled there, nobody releases the muto. Every later syslog() or closelog() in the process waits forever, and signal handlers don't run in the waiting threads.
- Example: A stream syslogd stops reading for a while, a thread blocks in syslog(), another one calls pthread_cancel() and pthread_join() on it, syslogd reads again, and the main thread calls syslog(). Actual: it hangs forever. Expected: it returns, as on Linux.
- Fix: Release the lock in a handler set with pthread_cleanup_push() around the connecting and sending, as glibc does.
- Run: `T=60 ./run syslog/cancel.c`
- Printed:

		BUG: syslog() in another thread hangs for 10 s after pthread_cancel(), expected no hang

## After a program closed all its descriptors, syslog() loses messages or writes them into its files

- Line 283, medium, ran on Windows.
- Problem: If the program closes the log socket, e.g. a daemon that closes all descriptors, writev() fails with EBADF, but with a datagram /dev/log the code neither reconnects nor falls back to the event log. If the program has opened a file that got the same number, writev() writes the log message into that file. glibc uses send(), which refuses files, and reconnects after each failure (but it also closes the file that has the number).
- Example: syslog(); close (3) to close (99); syslog (LOG_INFO, "second"): syslogd gets nothing, expected "second". Then open three data files and call syslog (LOG_INFO, "third"): data1 contains "<14>third", expected no change.
- Fix: Send with cygwin_sendmsg(), which fails with ENOTSOCK for a file, and reconnect after a failure with datagram sockets, too. If the error was EBADF or ENOTSOCK, don't close the old number, because it isn't the log's anymore.
- Run: `./run syslog/closed-fds.c`
- Printed:

		BUG: after closing all descriptors, syslogd got "(nothing)", expected the message "second" / data1 contains "<14>third" / BUG: syslog() wrote 10 bytes into the program's own files, expected 0

## openlog() with a non-ASCII name garbles or loses all messages if setlocale() wasn't called

- Line 400, medium, ran on Windows.
- Problem: openlog() converts the name from UTF-8 to wchar_t, even in the "C" locale, but vsyslog() converts it back with "%ls", which in the "C" locale only knows characters below 0x100. For other characters vfprintf() fails with EILSEQ, and vsyslog() returns without logging anything, not even to stderr or the event log. Characters from 0x80 to 0xff come out as one Latin-1 byte, which is invalid UTF-8.
- Example: Without setlocale(): openlog ("слуга", 0, LOG_USER); syslog (LOG_INFO, "hello"). Actual: no message at all. Expected: "слуга: hello", the same bytes that openlog() got.
- Fix: Keep the name as the multibyte string that openlog() got and print it with "%s". Convert it to wchar_t only for RegisterEventSourceW().
- Run: `./run syslog/ident.c`
- Printed:

		BUG: syslogd got "(nothing)", expected "слуга: hello"

## syslog() overflows the stack with a long message, which ends the program

- Line 395, medium, ran on Windows.
- Problem: vsyslog() puts the whole message on the stack with alloca(), and the format too (line 335). If the message is larger than what is left of the stack, Windows raises STATUS_STACK_OVERFLOW (0xC00000FD) and the process ends with status 127. alloca() never returns NULL, so the check after it does nothing.
- Example: syslog (LOG_INFO, "%s", p) with 3000000 bytes in the main thread (2100000 are enough), or with 100000 bytes in a thread whose stack has 64 KB. Actual: the program ends. Expected: it goes on, as on Linux, where glibc uses malloc().
- Fix: Allocate the message with vasprintf(), and free() it at the end. That also replaces class pass_handler.
- Run: `./run syslog/stack.c`
- Printed:

		BUG: a program that logged 3000000 bytes ended with status 127, expected status 0

## openlog() in one thread while another is in syslog() uses freed memory and overflows the stack

- Line 56, low, ran on Windows.
- Problem: openlog() replaces and frees process_ident without a lock, while vsyslog() in another thread reads it twice: first to measure the message, then to build it with vsprintf(). So vsyslog() can read freed memory, or write a longer name than it measured beyond its buffer on the stack. Two openlog() calls at once can free the same block twice.
- Example: One thread calls openlog() in a loop, with a short and a long name in turn, and another one calls syslog() in a loop. Actual: SIGSEGV within 8 seconds. Expected: no crash; on Linux, both functions are safe with threads.
- Fix: Take the same lock in openlog(), and in vsyslog() while it uses syslog_globals. Or let vsyslog() copy the name and the options under the lock first.
- Run: `T=60 ./run syslog/openlog-race.c`
- Printed:

		BUG: with openlog() in one thread and syslog() in another, the program was killed by signal 11 (Segmentation fault), expected status 0

## openlog() ignores LOG_NDELAY, so syslog() after chroot() doesn't reach syslogd

- Line 62, low, ran on Windows.
- Problem: LOG_NDELAY asks openlog() to connect to syslogd at once, but openlog() only stores the option and nothing ever looks at it. Programs use it to connect before chroot(), or to control which descriptor number the socket gets. After chroot(), /dev/log isn't found, so the messages go to the Windows event log.
- Example: openlog ("ndelay", LOG_NDELAY, LOG_USER); chroot ("jail"); syslog (LOG_INFO, "from the jail"). Actual: syslogd gets nothing. Expected: it gets the message, as on Linux.
- Fix: If logopt has LOG_NDELAY, take try_connect_guard in openlog() and call connect_syslogd() if there is no connection yet. Later messages must then keep using that socket if /dev/log can't be found anymore.
- Run: `./run syslog/ndelay.c`
- Printed:

		BUG: syslogd got "(nothing)", expected the message

## The first syslog() changes errno if no syslogd runs

- Line 268, low, ran on Windows.
- Problem: When connect_syslogd() doesn't find /dev/log, it leaves ENOENT in errno, and vsyslog() doesn't restore the old value. POSIX allows that, but glibc restores errno on purpose after a failed connect(). Code that logs an error first and looks at errno afterwards gets the wrong error, and only the first time.
- Example: Without /dev/log: errno = EACCES; syslog (LOG_INFO, "x"). Actual: errno is ENOENT (2) afterwards. Expected: still EACCES (13), as on Linux without /dev/log.
- Fix: Put `save_errno save;` at the beginning of connect_syslogd(), or of vsyslog() after the error text for %m has been fetched.
- Run: `./run syslog/errno.c`
- Printed:

		BUG: errno is 2 after syslog(), expected 13 as before

## What else was checked

I checked every function in syslog.cc, which is identical to upstream's, and each of the 12 bugs has a program that shows it on Windows with the unchanged DLL and passes on Linux; a trial DLL fixed the SIGPIPE, restart, late start, "%%m" and closed descriptor bugs. These suspicions were wrong: using the va_list twice (harmless on x86_64), openlog() with NULL or "", "%5m", newlines at the end, backslashes in the name, and /dev/null after chroot(). I left out as design or limits of Windows: no program name without openlog(), "PID n:" instead of "[n]", and the loss of messages over about 31,700 characters in the event log or 65,507 bytes to a datagram syslogd, and of event log messages if the name is "", "System" or "Security". The fix for pthread_cancel() is untested: just disabling cancellation in vsyslog() isn't enough, because the cancelled thread then keeps waiting for syslogd.
