# Bugs found in winsup/cygwin/libc/minires.c

[README.md](../README.md) explains this.

## res_query() in several threads fails, and can replace the program's stdin with a socket

- Line 270, high, ran on Windows.
- Problem: All threads share the one static `res`, without a lock; on Linux, `_res` is thread-local and res_query() is MT-safe. res_ninit() sets RES_INIT first and fills in the rest later, so other threads use a half-initialized state: they send to an empty server address, or close descriptor 0, because sockfd is still 0. With /etc/resolv.conf, the threads also share one UDP socket and throw away each other's answers.
- Example: 4 threads make the first res_query() of the program at the same time, in the default configuration without /etc/resolv.conf: up to 3 of the 4 lookups fail with "Address family not supported by protocol". Sometimes descriptor 0 is a socket afterwards. Expected: 4 answers, and stdin unchanged.
- Fix: Give each thread its own state: let `__res_state()` return a struct in the thread's local storage (`_my_tls.locals`), and use it in the functions without "n", too. Static initialization of sockfd to -1 would also protect stdin.
- Run: `T=120 ./run libc-minires/threads.c`
- Printed:

		BUG: the first lookups of a program, in 4 threads at once: in 20 of 20 programs, some failed, and 4 lost their stdin; expected: 0 and 0

## dn_expand() and gethostbyname2() hang forever if a compressed name points to itself

- Line 867, high, ran on Windows.
- Problem: dn_expand() follows compression pointers without a limit, and a pointer alone doesn't use up the output buffer, so a pointer to itself is an endless loop. dn_length1(), which gethostbyname2() uses, has no limit at all. A hostile answer thus hangs the program at full CPU load, and not even SIGKILL ends it. (Windows' resolver, the default, never passes on such a name, but answers that come through /etc/resolv.conf or the program's own sockets can contain it.)
- Example: dn_expand() of the 2 bytes c0 0c at offset 12 of a message never returns; expected: -1 at once. gethostbyname2() hangs if the name of the answer record points to itself.
- Fix: Count the pointers in both functions, and fail after e.g. 127 of them. In dn_length1(), also fail if the length exceeds 255.
- Run: `T=60 ./run libc-minires/expandloop.c`
- Printed:

		BUG: dn_expand() hangs; expected: it fails at once / BUG: gethostbyname2() hangs; expected: it fails at once

## res_query() loops forever if the DNS server closes the TCP connection without an answer

- Line 358, high, ran on Windows.
- Problem: get_tcp_buf() only treats a negative result of read() as an error. At the end of the file, read() returns 0, so the loop goes on forever at full CPU load. Not even SIGKILL ends the process then. This needs /etc/resolv.conf, as Windows' resolver is used otherwise.
- Example: A server answers by UDP with the TC bit, accepts the TCP connection, reads the query and closes the connection. res_query() never returns; expected (and on Linux): -1.
- Fix: In get_tcp_buf(), return -1 if read() returns 0, too.
- Run: `T=60 ./run libc-minires/tcpeof.c`
- Printed:

		BUG: res_query() is still running after 15 s; expected: it returns -1

## res_query() keeps its socket open and later uses or closes a stranger's descriptor

- Line 473, medium, ran on Windows.
- Problem: With /etc/resolv.conf, res_nsend() leaves its UDP socket open after the query, and only remembers the number. After fork(), the child's next lookup closes that number, whatever it is by then. If the program has closed all its descriptors, all later lookups fail, and each res_init() forgets the old socket and leaks it. Linux and BSD close the socket after each query.
- Example: A program calls res_query() and forks. The child closes all descriptors from 3 on, opens its log file (descriptor 3) and calls res_query(): the log file is closed, and descriptor 3 is now a socket. Expected: the log file stays open. Also: 50 times res_init() and res_query() leak 50 descriptors.
- Fix: Call res_nclose(statp) at the end of res_nsend(), on every way out, and keep errno. Then the check of the pid isn't needed anymore.
- Run: `T=60 ./run libc-minires/keptsocket.c`
- Printed:

		BUG: res_query() in a child closed the program's log file, descriptor 3, and put its socket there; expected: it stays open

## dn_comp() writes a NULL pointer behind the end of the caller's array of names

- Line 950, medium, ran on Windows.
- Problem: lastdnptr points behind the last element of dnptrs, as in BIND and glibc. dn_comp() only checks that there is room for the new name, but then also writes the final NULL behind it. So once the list is full, it overwrites 8 bytes behind the array.
- Example: unsigned char `*list[4]` = {msg, NULL}; call dn_comp(name, p, n, list, list + 4) with 3 different names. The third call writes NULL to list[4]. Expected: the name isn't recorded anymore.
- Fix: Record a name only if &dnptrs[i + 1] < lastdnptr.
- Run: `./run libc-minires/dnptrs.c`
- Printed:

		BUG: call 3 of dn_comp() wrote NULL behind the end of dnptrs[4]; expected: no change there

## A DNS server that closes the TCP connection at once kills the program with SIGPIPE

- Line 397, medium, ran on Windows.
- Problem: get_tcp() sends the length and the query with two write() calls. If the server has already closed the connection, e.g. because of a limit, the first write() makes it send a reset, and the second one raises SIGPIPE, which ends the program. glibc sends both with one writev(), so it only gets an error when it reads.
- Example: A server answers by UDP with the TC bit, then accepts each TCP connection and closes it at once. res_query() ends the program with signal 13, in 1 to 10 of 10 tries; expected: it returns -1. Needs /etc/resolv.conf.
- Fix: Send the length and the query with one call, best with sendmsg() and MSG_NOSIGNAL.
- Run: `T=100 ./run libc-minires/sigpipe.c`
- Printed:

		BUG: res_query() ended the program with SIGPIPE (1 time), and hung in 0 cases; expected: it returns -1

## The ids of DNS queries are predictable, and the first one is always 0

- Line 658, medium, ran on Windows.
- Problem: res_nquery() takes the id from the state before res_nsend() initializes it, so the first query of a program without res_init() always has the id 0. After res_init(), the id is computed from getpid() and getppid() only, and each next one from the previous id and the name. An attacker who wants to forge answers then only has to guess the port. glibc uses random ids. This matters with /etc/resolv.conf; otherwise Windows makes the queries.
- Example: 5 processes each make their first query: the ids are 0 0 0 0 0. After res_init(), the next id is (ppid ^ pid << 8 ^ pid >> 8) & 0xffff. Expected: random numbers.
- Fix: Set statp->id = arc4random () in res_nmkquery() for each query, and remove the computation in res_ninit() and at the end of res_nmkquery().
- Run: `T=60 ./run libc-minires/ids.c`
- Printed:

		BUG: ids of the first query of 5 processes: 0 0 0 0 0; expected: 5 random numbers

## res_search() doesn't try the search list after NO_DATA or SERVFAIL for the bare name

- Line 798, medium, ran on Windows.
- Problem: res_nsearch() first asks for the name as it is, and only goes on with the search list if the answer is HOST_NOT_FOUND. If the bare name exists without such a record, e.g. because it is also a top-level domain, or if the server answers SERVFAIL for it, the lookup fails although the host exists. glibc goes on in these cases. This also affects the default configuration and gethostbyname2(), because the code is the same with Windows' resolver.
- Example: With "search corp.example" and an existing host dev.corp.example, res_search("dev", C_IN, T_A, ...) returns -1 with NO_DATA, because "dev" is a top-level domain. Expected, as on Linux: the address of dev.corp.example.
- Fix: Go on with the search list also after NO_DATA and TRY_AGAIN, both before and in the loop. At the end, report NO_DATA or TRY_AGAIN if any of the names gave that.
- Run: `./run libc-minires/search.c`
- Printed:

		BUG: "dev.corp.example" exists, and "dev" is a top-level domain without an address: res_search("dev") returned -1 (h_errno 4); expected: the answer for "dev.corp.example"

## res_query() fails if one of several name servers doesn't help, without asking the next one

- Line 516, medium, ran on Windows.
- Problem: If sendto() fails for a server, or if the server answers SERVFAIL, REFUSED or NOTIMP, res_nsend() gives up at once. With "options attempts:1", it asks only one server in total, because it counts all servers together. As it starts with another server each time, every second lookup fails with two servers. glibc asks the next server in all these cases.
- Example: /etc/resolv.conf has two name servers; the first one answers REFUSED or SERVFAIL, is unreachable, or is silent with attempts:1, and the second one works. 5 of 10 lookups fail; expected: none.
- Fix: Loop statp->retry * statp->nscount times. After a failed sendto(), SERVFAIL, REFUSED or NOTIMP, go on with the next server, and report the error only at the end.
- Run: `T=100 ./run libc-minires/servers.c`
- Printed:

		BUG: first server is unreachable, second one works: 5 of 10 lookups succeeded (h_errno -1, Network is unreachable); expected 10

## res_query() fails in programs that have more than about 1088 open descriptors

- Line 524, medium, ran on Windows.
- Problem: res_nsend() uses an fd_set for 1024 descriptors on the stack, but Cygwin allows 3200. With a larger descriptor, FD_SET() writes behind the fd_set, and select() also reads what earlier calls have left on the stack there, as descriptors to wait for. In the current build, the write only hits an unused part of the stack, but select() then reports other descriptors, and the lookup fails. glibc uses poll().
- Example: With /etc/resolv.conf, a program opens /dev/null until it has 1088 descriptors, then calls res_query(): it returns -1 with h_errno -1. Expected: the answer.
- Fix: Use poll() with the one descriptor instead of cygwin_select().
- Run: `T=100 ./run libc-minires/manyfds.c`
- Printed:

		BUG: with 1088 open descriptors, res_query() fails (exit 1); expected: an answer

## res_query() fails with EINTR if any signal handler runs while it waits

- Line 535, medium, ran on Windows.
- Problem: res_nsend() treats a select() that a signal interrupted as a fatal error. select() always fails with EINTR then, even if the handler has SA_RESTART. So with /etc/resolv.conf, a timer or the end of a child makes a lookup fail. glibc goes on waiting for the rest of the time.
- Example: signal(SIGUSR1, handler); the signal arrives while res_query() waits for a server that needs 0.7 s. It returns -1, "Interrupted system call". Expected: the answer.
- Fix: If waiting fails with EINTR, wait again for the rest of the timeout. read() in get_tcp_buf() needs the same.
- Run: `./run libc-minires/eintr.c`
- Printed:

		BUG: a signal (1) during res_query(): it returned -1 (h_errno -1, Interrupted system call); expected: an answer

## dn_expand() doesn't escape dots and zero bytes in labels, so names look like others

- Line 858, medium, ran on Windows.
- Problem: dn_expand() copies the bytes of a label unchanged. A dot in a label then looks like the end of the label, and a 0 byte ends the string early, so that a foreign name can look like a trusted one. glibc writes `"\."` and "\000" instead. dn_comp() doesn't understand such escapes either, so it encodes `"john\.doe.example.com"` wrongly.
- Example: A PTR record with the labels "www.good.example\0x", "evil", "test": dn_expand() gives "www.good.example". Expected: `"www\.good\.example\000x.evil.test"`.
- Fix: Escape special characters in dn_expand() as ns_name_ntop() of BIND does: a backslash before . ; \ ( ) @ $ " and \DDD for what isn't printable. Decode them in dn_comp(), and let dn_length1() count them.
- Run: `./run libc-minires/escape.c`
- Printed:

		BUG: a label with a 0: dn_expand() returned 30, "www.good.example"; expected "www\.good\.example\000x.evil.test"

## res_close() closes stdin if the program hasn't looked up anything

- Line 346, medium, ran on Windows.
- Problem: The static `res` starts with zeros, so sockfd is 0 until res_ninit() sets it to -1. res_close() before that closes descriptor 0. glibc and BSD do nothing if RES_INIT isn't set.
- Example: A program calls res_close() when it ends or cleans up, without an earlier lookup: fcntl(0, F_GETFD) then fails with EBADF. Expected: stdin stays open.
- Fix: Return from res_close() at once if RES_INIT isn't set in res.options.
- Run: `./run libc-minires/resclose.c`
- Printed:

		BUG: res_close() closed stdin (descriptor 0); expected: it stays open

## res_send() returns -1 instead of the answer if a name or record doesn't exist

- Line 608, medium, ran on Windows.
- Problem: res_nsend() looks at the response code and the number of answers itself, and returns -1 for NXDOMAIN, for other errors, and for answers without records in the answer section. So a program can't get the length of such an answer, e.g. to read the SOA or NS records in it. In glibc and BSD, res_send() returns the length of any answer, and only res_query() looks at the code.
- Example: With /etc/resolv.conf: res_mkquery() for a name that doesn't exist, then res_send(): returns -1. Expected: the length of the answer, 37.
- Fix: Let res_nsend() return rslt for every answer that matches the query, and move the switch that sets res_h_errno to res_nquery().
- Run: `./run libc-minires/rcodes.c`
- Printed:

		BUG: res_send(), the name doesn't exist: returned -1 (rcode 3); expected: the length of the answer, 37

## res_send() rejects the answer if the query has an OPT record

- Line 572, medium, ran on Windows.
- Problem: To check the answer, res_nsend() compares everything behind the header of the query with the answer, not only the question. If the program has added an OPT record (EDNS), the right answer never matches, and the lookup fails with TRY_AGAIN after all retries. The comparison is also case-sensitive, so answers of a server that changes the case of the name are rejected, too. glibc compares only the question and ignores the case.
- Example: With /etc/resolv.conf: res_mkquery(), append an 11-byte OPT record, set ARCOUNT to 1, res_send(): returns -1 with h_errno 2. Expected: the answer.
- Fix: Compare only the name, type and class of the question (length from dn_skipname() plus QFIXEDSZ), and ignore the case of letters.
- Run: `./run libc-minires/opt.c`
- Printed:

		BUG: query with an OPT record: res_send() returned -1 (h_errno 2) after 0.0 s; expected: the answer, 49 bytes

## res_send() for the root name "." always fails in the default configuration

- Line 455, low, ran on Windows.
- Problem: Without /etc/resolv.conf, res_nsend() expands the name of the query with dn_expand() and passes it to Windows' resolver. The root name becomes an empty string, which DnsQuery_A() doesn't accept. res_query(".") fails, too, if it is the first lookup of the program, because it goes through res_nsend() only then.
- Example: res_query(".", C_IN, T_NS, ...) as the first lookup returns -1 with HOST_NOT_FOUND, and the same call again returns 228 bytes. Expected: the answer both times.
- Fix: In res_nsend(), pass "." to os_query if DomName is empty.
- Run: `./run libc-minires/rootname.c`
- Printed:

		BUG: res_query (".", C_IN, T_NS) as the first lookup of a program returned -1 (h_errno 1), then the same returned 228; expected: the answer both times

## res_mkquery() always asks for recursion, even without RES_RECURSE

- Line 659, low, ran on Windows.
- Problem: res_nmkquery() always sets the RD bit. It ignores that the program has removed RES_RECURSE from `_res.options`, as tools do that want to know what a server knows itself. They silently get recursive answers.
- Example: `_res.options` &= ~RES_RECURSE; res_mkquery(...): bit 0 of byte 2 of the query is 1. Expected: 0.
- Fix: Set RD only if RES_RECURSE is set. Call res_ninit() first if RES_INIT isn't set, so that the default options are there.
- Run: `./run libc-minires/recurse.c`
- Printed:

		BUG: without RES_RECURSE, the RD bit of the query is 1; expected 0

## dn_comp() writes a wrong name if an earlier one is beyond offset 16383

- Line 950, low, ran on Windows.
- Problem: A compression pointer has 14 bits for the offset, but dn_comp() records names up to offset 0xBFFF. For a name beyond 0x3FFF, the high bits get lost in the type bits of the pointer, and it points to something else in the message. This only happens in messages of more than 16 KB, such as large TCP answers.
- Example: "www.right.test" is at offset 0x4123 and "wrong.example" at 0x123. dn_comp("www.right.test") with the list of names then writes c1 23, which means "wrong.example". Expected: the name itself.
- Fix: Record a name only if cptr - dnptrs[0] < 0x4000.
- Run: `./run libc-minires/ptroffset.c`
- Printed:

		BUG: dn_comp() of "www.right.test" wrote 2 bytes, which dn_expand() expands to "wrong.example"

## dn_skipname() and dn_expand() accept names that the end of the message cuts off

- Line 987, low, ran on Windows.
- Problem: dn_skipname() doesn't check the end before it reads the length byte, or for the second byte of a pointer. dn_expand() doesn't check it before the next length byte, or for that second byte. They read 1 or 2 bytes behind the message, and if old data there fits, they return a length beyond the end instead of -1. A program that relies on the check then goes on behind the end.
- Example: dn_skipname(p, eom) with p == eom and the byte c0 there returns 2; "\3www\xc0" at the end of the message returns 6 of 5 bytes. Expected, as on Linux: -1.
- Fix: Compare comp_dn with the end before each byte is read, in dn_skipname(), dn_expand() and dn_length1(), and return -1.
- Run: `./run libc-minires/skipname.c`
- Printed:

		BUG: dn_skipname() with half of a pointer returned 6, expected -1

## res_query() crashes with a division by zero if there is no name server

- Line 480, low, ran on Windows.
- Problem: res_nsend() computes statp->id % statp->nscount without checking for 0. nscount is 0 if the program has cleared the list to enter its own servers and found none. It is also 0 after a res_ninit() that found no server, because that leaves RES_INIT set. The second case needs a Windows that reports no DNS configuration at all, which I didn't see.
- Example: With /etc/resolv.conf: res_init(); `_res.nscount` = 0; res_query(...): the program ends with an arithmetic exception. Expected, as on Linux: -1.
- Fix: In res_nsend(), behind the part for os_query, return -1 with NETDB_INTERNAL and errno ESRCH if nscount <= 0.
- Run: `./run libc-minires/noserver.c`
- Printed:

		BUG: res_query() with _res.nscount == 0: the process ended with status 0x7f00; expected: it returns -1

## What else was checked

I checked every function with a fake DNS server on Windows, and compared with glibc on Linux; the file is the same as upstream's. Most bugs in the lookups need /etc/resolv.conf, because Cygwin uses Windows' resolver otherwise; the thread race, res_search(), the root name, res_close() and the `dn_` functions don't. A DLL with tentative fixes cured all bugs except the thread and escaping ones, for which I tried no fix. I dropped the ignored ndots, the missing check for 255 bytes in dn_comp(), and the retry after a wrong answer, because comments say that they are on purpose, and TCP without a timeout, because from memory glibc has none either.
