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

## res_query() fails with EINTR if any signal handler runs while it waits

- Line 535, medium, ran on Windows.
- Problem: res_nsend() treats a select() that a signal interrupted as a fatal error. select() always fails with EINTR then, even if the handler has SA_RESTART. So with /etc/resolv.conf, a timer or the end of a child makes a lookup fail. glibc goes on waiting for the rest of the time.
- Example: signal(SIGUSR1, handler); the signal arrives while res_query() waits for a server that needs 0.7 s. It returns -1, "Interrupted system call". Expected: the answer.
- Fix: If waiting fails with EINTR, wait again for the rest of the timeout. read() in get_tcp_buf() needs the same.
- Run: `./run libc-minires/eintr.c`
- Printed:

		BUG: a signal (1) during res_query(): it returned -1 (h_errno -1, Interrupted system call); expected: an answer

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

## What else was checked

I checked every function with a fake DNS server on Windows, and compared with glibc on Linux; the file is the same as upstream's. Most bugs in the lookups need /etc/resolv.conf, because Cygwin uses Windows' resolver otherwise; the thread race, res_search(), the root name, res_close() and the `dn_` functions don't. A DLL with tentative fixes cured all bugs except the thread and escaping ones, for which I tried no fix. I dropped the ignored ndots, the missing check for 255 bytes in dn_comp(), and the retry after a wrong answer, because comments say that they are on purpose, and TCP without a timeout, because from memory glibc has none either.
