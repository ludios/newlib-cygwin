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
