# Bugs found in winsup/cygwin/syslog.cc

[README.md](../README.md) explains this.

## After a restart of a syslogd with a datagram socket, running programs lose all messages silently

- Line 283, high, ran on Windows.
- Problem: A datagram /dev/log is a UDP socket, and a restarted syslogd gets another port. The program's socket stays connected to the old port, where sending always succeeds, and the code only reconnects stream sockets. So every later message vanishes, without the fallback to the Windows event log, until the program ends or calls closelog().
- Example: syslog (LOG_INFO, "before"); syslogd closes its datagram socket and binds a new one to /dev/log; syslog (LOG_INFO, "after") three times. Actual: the new syslogd gets 0 of 3 messages. Expected: 3, as on Linux.
- Fix: Look at /dev/log again for each message unless the connection is a stream: change `if (syslogd_inited == not_inited)` in try_connect_syslogd() to `if (syslogd_inited != inited_stream)`. A trial DLL with that passed the test.
- Run: `./run syslog/dgram-restart.c`
- Printed:

		BUG: the restarted syslogd got 0 of 3 messages, expected 3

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

## What else was checked

I checked every function in syslog.cc, which is identical to upstream's, and each of the 12 bugs has a program that shows it on Windows with the unchanged DLL and passes on Linux; a trial DLL fixed the SIGPIPE, restart, late start, "%%m" and closed descriptor bugs. These suspicions were wrong: using the va_list twice (harmless on x86_64), openlog() with NULL or "", "%5m", newlines at the end, backslashes in the name, and /dev/null after chroot(). I left out as design or limits of Windows: no program name without openlog(), "PID n:" instead of "[n]", and the loss of messages over about 31,700 characters in the event log or 65,507 bytes to a datagram syslogd, and of event log messages if the name is "", "System" or "Security". The fix for pthread_cancel() is untested: just disabling cancellation in vsyslog() isn't enough, because the cancelled thread then keeps waiting for syslogd.
