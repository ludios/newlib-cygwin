# Bugs found in winsup/cygwin/netdb.cc

[README.md](../README.md) explains this.

## setservent(0) after setservent(1) closes the stream, but getservent() and endservent() go on using it

- Line 233, medium, ran on Windows.
- Problem: cygwin_setservent() closes svc_file, but only assigns a new value if stay_open is nonzero, so after setservent(0) the variable still points to the closed FILE. getservent() then reads from the freed buffer of that FILE, or from whatever file of the program got the same FILE, and endservent() or the next setservent() closes that file. cygwin_setprotoent() (line 348) has the same bug.
- Example: setservent(1); getservent(); setservent(0); getservent() returns the second entry (echo 7/udp) from freed memory, not the first one (echo 7/tcp); with malloc() in between, it returned an entry made of the program's own data. setservent(1); setservent(0); f = fopen("log.txt", "w"); endservent(); then fprintf(f, ...) fails with EBADF, because endservent() has closed f; on Linux it writes the line.
- Fix: In both functions, always assign: svc_file = stay_open ? open_services_file () : NULL; and the same for proto_file.
- Run: `./run netdb/setservent0.c`
- Printed:

		BUG after endservent (), fprintf () = -1, fflush () = 0 (Bad file descriptor) for the program's own file, expected: 4, 0

## endservent() and setservent() clear the entry that getservent() has returned

- Line 281, medium, ran on Windows.
- Problem: endservent() and setservent() call free_servent(), which frees the strings of the static struct and sets s_name, s_proto and s_aliases to NULL and s_port to 0. POSIX only lets a later getservent(), getservbyname() or getservbyport() invalidate the entry, and with glibc it stays valid. So the usual search loop, which calls endservent() and then uses the entry that it found, gets NULL pointers and port 0. endprotoent() and setprotoent() (lines 403 and 353) do the same.
- Example: setservent(0); while ((s = getservent()) && strcmp(s->s_name, "telnet")); endservent(); then s->s_name is NULL and s->s_port is 0, so strlen(s->s_name) would crash. Expected, as on Linux: telnet, 23, tcp.
- Fix: Remove the calls of free_servent() and free_protoent() from the set...ent() and end...ent() functions. getservent() and getprotoent() already free the old entry before they read the next one.
- Run: `./run netdb/afterend.c`
- Printed:

		BUG service after endservent (): name NULL, port 0, proto NULL, aliases NULL, expected: telnet, 23, tcp

## getservent() and getprotoent() crash on a line without a port, protocol or number

- Line 189, medium, ran on Windows.
- Problem: parse_services_line() passes the result of strtok_r() to strchr() and writes through the result of that without checking either for NULL. parse_protocol_line() passes a NULL from strtok_r() to atoi() (line 312). So one malformed line in C:\Windows\System32\drivers\etc\services or protocol crashes every program that lists the entries, while glibc skips the line or returns it with an empty protocol.
- Example: A line "foo", "foo 1234" or "// my services" in the file services, or a UTF-8 byte order mark before the "#" of a comment in the first line: getservent() dies of SIGSEGV. Expected: it goes on to the next good line, as glibc did with the same lines. To leave the system's file alone, the test program changes the directory's name in the memory of the unchanged DLL to a directory of its own.
- Fix: If port, the '/' in it, or the protocol's number is missing, free the line and continue with the next one, as the code already does for a line without a name.
- Run: `./run netdb/badline.c`
- Printed:

		BUG getservent (), line without a protocol: signal 11 (Segmentation fault), expected: exit status 0, as it goes on to the good line

## setservent(1) and setprotoent(1) leak their file descriptor into programs started with exec

- Line 33, low, ran on Windows.
- Problem: open_system_file() opens the file with the mode "rt", so without the close-on-exec flag. Each program that the process starts between setservent(1) and endservent() inherits a descriptor that it can't know about. glibc opens its files with close-on-exec.
- Example: setservent(1); setprotoent(1); then fork() and execl(): the new program has descriptors 3 and 4 open for the files services and protocol. Expected, as on Linux: none.
- Fix: Open the file with the mode "rte" instead of "rt".
- Run: `./run netdb/cloexec.c`
- Printed:

		BUG 2 descriptors inherited through exec, expected: 0

## What else was checked

I checked every function of netdb.cc, ran the test programs in the VM, and ran the same calls with glibc on Linux. Two suspicions were wrong: ftell() in text mode doesn't lose its place in the CRLF files (277 services and 19 protocols are listed with and without setservent(1) or setprotoent(1)), and reading very long lines, lines without a newline and alias lists is correct by reading the code. Linux also returned extra entries after a forked child that shares the open stream called exit(), so I didn't pursue that. The functions aren't thread-safe, but POSIX allows that, so I didn't report it; nothing was left unsettled.
