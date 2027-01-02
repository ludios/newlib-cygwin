# Bugs found in winsup/cygwin/libc/minires-os-if.c

[README.md](../README.md) explains this.

## res_query() writes up to 12 bytes behind a small answer buffer

- Line 266, medium, ran on Windows.
- Problem: cygwin_query() tells dn_comp() that AnsLength - 4 bytes are free at AnsPtr + 12, but only AnsLength - 16 are. The name of the question and the 4 bytes of type and class after it are then written behind the buffer. This happens with every buffer of 5 or more bytes that is too small for the header and the question.
- Example: res_query ("localhost", ns_c_in, ns_t_a, b, 15) writes 12 bytes behind b and returns 50. Expected: nothing is written behind the buffer (glibc returns -1 or the cut-off answer).
- Fix: Pass AnsLength - HFIXEDSZ - QFIXEDSZ instead of AnsLength - 4 to dn_comp(). Verified with a changed DLL.
- Run: `./run libc-minires-os-if/overflow.c`
- Printed:

		BUG: res_query() with a buffer of 15 bytes returned 50 and wrote 12 bytes behind it; expected: 0

## res_query() returns Windows structures instead of record data for TLSA, NAPTR, DS, DNSKEY

- Line 170, medium, ran on Windows.
- Problem: The default case of write_record() copies rr->Data and assumes that Windows leaves types above 16 in wire format. Windows 11 does that only for types it doesn't know (SSHFP, CAA, HTTPS). For TLSA, DS, DNSKEY, NAPTR, DNAME, RRSIG, NSEC, NSEC3, NSEC3PARAM and DHCID, among others, it returns C structures with little-endian numbers, padding and pointers, so the caller gets wrong data and addresses of the process.
- Example: res_query (name, ns_c_in, 52 `/*` TLSA `*/`, ...) for a record 03 01 01 HASH returns 03 01 01 00 20 00 00 00 00 HASH, 41 bytes instead of 35. A NAPTR record arrives as 40 bytes with four pointers instead of its strings. glibc returns what the server sent. DnsQuery_A() returned the same kind of structures for the public names example.com (DS, DNSKEY), sip2sip.info (NAPTR) and `_25._tcp.mail.ietf.org` (TLSA).
- Fix: Add cases to write_record() for the types that have a structure in windns.h (at least NAPTR, DNAME, DS, RRSIG, NSEC, DNSKEY, DHCID, NSEC3, NSEC3PARAM, TLSA), which write their fields in network byte order and their names with PUTDOMAIN without compression. Keep the default case for the rest.
- Run: `./run libc-minires-os-if/rdata.c`
- Printed:

		BUG: TLSA: 41 bytes: \03\01\01\00\20\00\00\00\00abcdefghijklmnopqrstuvwxyz012345; expected: 35 bytes: \03\01\01abcdefghijklmnopqrstuvwxyz012345

## Signals, even SIGKILL, wait until DnsQuery_A() returns, 11 s without a DNS server

- Line 209, medium, ran on Windows.
- Problem: cygwin_query() calls DnsQuery_A() directly in the calling thread, and nothing can interrupt it. While no DNS server answers, it takes about 11 s. Until then no signal handler runs, and neither alarm() nor kill -9 ends the program.
- Example: alarm (1); res_query (...) while the DNS server doesn't answer: the SIGALRM handler runs after 11.1 s instead of 1 s. kill -9 after 1 s ends the process after 11.1 s. On Linux, both take 1.0 s.
- Fix: Run DnsQuery in a helper thread (cygthread), or use DnsQueryEx() with a callback and DnsCancelQuery(), and wait for it with cygwait(), which handles signals and thread cancellation.
- Also in: net.cc
- Run: `./run libc-minires-os-if/signals.c`
- Printed:

		BUG: kill -9 after 1 s ended the process after 11.1 s; expected: 1.0

## The answer of res_send() has the two bytes of the query's id swapped

- Line 199, medium, ran on Windows.
- Problem: cygwin_query() reads the id from the buffer with memcpy(), so in little-endian order, but writes it back with PUTSHORT(), which is big-endian. A program that checks the id of the answer, as it should, rejects it unless both bytes happen to be equal. Commit 905f51d7978e wanted to make the ids match.
- Example: res_mkquery(), then res_send() with the id bytes 12 34: the answer begins with 34 12. Expected: 12 34, as on Linux.
- Fix: Read the id in network byte order: Id = AnsPtr[0] << 8 | AnsPtr[1]. Verified with a changed DLL.
- Run: `./run libc-minires-os-if/sendid.c`
- Printed:

		BUG: id of the query: 1234, id of the answer: 3412; expected: the same

## res_query() mangles UTF-8 in TXT records and names, and in the name it asks for

- Line 209, medium, ran on Windows.
- Problem: DnsQuery_A() converts everything from and to the ANSI code page of Windows, e.g. 1252. So UTF-8 text in TXT records and names, such as DNS-SD service names, arrives in that code page, with '?' for characters that it lacks. A name with UTF-8 passed to res_query() is taken for CP1252, so Windows asks the server for a different name.
- Example: A TXT record with "Gr\303\274\303\237e \346\227\245" arrives as "Gr\374\337e ?". res_query ("b\303\274ro.test", ...) fails with HOST_NOT_FOUND, because the server is asked for "b\303\243\302\274ro.test". glibc passes all of this on unchanged.
- Fix: Call DnsQuery_UTF8() instead of DnsQuery_A(), and add it to autoload.cc. Verified with a changed DLL; bytes that aren't valid UTF-8 still get converted.
- Run: `./run libc-minires-os-if/utf8.c`
- Printed:

		BUG: type 16 of "txt.test": \07Gr\fc\dfe\20?; expected: \0bGr\c3\bc\c3\9fe\20\e6\97\a5

## h_errno is NO_RECOVERY instead of TRY_AGAIN if the DNS server can't be reached

- Line 246, low, ran on Windows.
- Problem: If nothing listens on the port of the DNS server, or the network is unreachable, DnsQuery_A() fails with 10054 (WSAECONNRESET) or 10051 (WSAENETUNREACH). Both end in the default case, which reports a permanent error. So programs give up instead of trying again later.
- Example: res_query() while the DNS server isn't running: h_errno is 3 (NO_RECOVERY). Expected: 2 (TRY_AGAIN), as with glibc.
- Fix: Map WSAECONNRESET, WSAENETUNREACH and WSAEHOSTUNREACH to TRY_AGAIN, like ERROR_TIMEOUT. DNS_ERROR_NO_DNS_SERVERS probably belongs there, too.
- Run: `./run libc-minires-os-if/unreachable.c`
- Printed:

		BUG: res_query() with a DNS server that isn't running: -1, h_errno 3 (NO_RECOVERY); expected: -1, 2 (TRY_AGAIN). (The program makes DnsQuery_A() in its own process ask a server of its own, with the DLL's flags; I didn't change the DNS settings of Windows.)

## res_query() returns too small a length when the last name doesn't fit

- Line 38, low, ran on Windows.
- Problem: If dn_comp() fails for lack of space, PUTDOMAIN counts strlen() bytes for the name, but it needs up to 2 more. So the length that res_query() returns can be smaller than the buffer although the answer is cut off, and the TC bit isn't set either. The caller takes the broken answer for a complete one.
- Example: An answer with one SRV record needs 62 bytes. With a buffer of 61 bytes, res_query() returns 60, and the name lacks its final 0. Expected: 61 or more, as with glibc.
- Fix: Add strlen(d) + 2 in PUTDOMAIN if dn_comp() fails. Verified with a changed DLL.
- Run: `./run libc-minires-os-if/truncated.c`
- Printed:

		BUG: res_query() with a buffer of 61 bytes returned 60, but the answer has 62 bytes and is cut off: \04mail\07example\03org; expected: 61 or more

## Non-ASCII DNS suffixes in the registry: the search list gets garbage from the stack

- Line 328, low, ran on Windows.
- Problem: get_registry_dns_items() converts SearchList into an array of in->Length bytes, i.e. 2 per character, but UTF-8 can need 3. Then the string has no final 0, and the parser reads, and may write, behind the array. If the locale can't represent a character, wcstombs() returns -1, and the parser reads an uninitialized array.
- Example: SearchList = "中国公司.中国" and res_init(): in C.UTF-8, `_res.dnsrch[0]` ends after the first byte of the sixth character, followed by stack contents. In C and ISO-8859-1, the list is lost. Expected: the whole name.
- Fix: Make the array in->Length / 2 * 3 + 1 bytes long, and convert to UTF-8 regardless of the locale, e.g. with WideCharToMultiByte (CP_UTF8, ...), then terminate it. Verified with a changed DLL.
- Run: `./run libc-minires-os-if/searchlist.c`
- Printed:

		BUG: locale C.UTF-8: search list: \e4\b8\ad\e5\9b\bd\e5\85\ac\e5\8f\b8.\e4XX; expected: \e4\b8\ad\e5\9b\bd\e5\85\ac\e5\8f\b8.\e4\b8\ad\e5\9b\bd. (XX is what the program had left on the stack. It simulates the registry value by replacing the result of RtlQueryRegistryValues() in its own process.)

## res_query() for a NULL record returns an empty answer as success

- Line 254, low, ran on Windows.
- Problem: For records of the types NULL and NXT, DnsQuery_A() returns success with an empty list. cygwin_query() doesn't check for that and returns 12, a header without question or records, with h_errno 0. Callers can normally rely on at least one record if res_query() succeeds.
- Example: res_query (name, ns_c_in, ns_t_null, ...) for a name with a NULL record returns 12 with 0 questions and 0 records. glibc returns the record. Since Windows doesn't give it out, -1 with NO_DATA would be right.
- Fix: If pQueryResultsSet is NULL after success, set res_h_errno to NO_DATA and return -1. Verified with a changed DLL.
- Run: `./run libc-minires-os-if/nullrr.c`
- Printed:

		BUG: res_query() returned 12, with 0 question and 0 records; expected: -1, or 1 question and 1 record

## res_init() uses 255.255.255.255 as DNS server if Windows knows none

- Line 476, low, ran on Windows.
- Problem: Without an IPv4 DNS server, GetNetworkParams() returns one entry with an empty string. cygwin_inet_addr() returns INADDR_NONE for it, but get_dns_info() only checks for 0, so 255.255.255.255 becomes a server. That also keeps get_registry_dns() from looking for servers in the registry; get_registry_dns_items() has the same wrong check in line 340. It only matters if /etc/resolv.conf exists, but has no nameserver line.
- Example: /etc/resolv.conf with only "search corp.example", on a computer without an IPv4 DNS server: res_init() returns 0, and res_query() fails with EACCES, because it sends to the broadcast address. Expected: a server from the registry, or -1 with ENONET ("no dns server found").
- Fix: Compare with INADDR_NONE instead of 0 in both places, as get_resolv() in minires.c does.
- Run: `./run libc-minires-os-if/nodns.c`
- Printed:

		BUG: res_init() = 0, errno 0, servers: 1 255.255.255.255; expected: none, or one from the registry. (The program simulates the missing server by emptying the string that GetNetworkParams() returns in its own process.)

## What else was checked

I checked every function of the file, which is identical to upstream's, by letting the real DnsQuery_A() ask a DNS server inside the test program, with about 65 record types and 20 kinds of answers; the same programs ran on Linux where that made sense. Wrong suspicions: on failure DnsQuery_A() never returned a list, so the missing DnsFree() there leaks nothing, and the wrong WKS code is never reached, because Windows 11 refuses such records itself. The `continue` in line 285 would loop forever if records came in the wrong section order, but I found nothing that makes Windows 11 do that (CNAMEs, additional records, mDNS, local names), so I don't report it. I couldn't settle which error codes the DNS Client service returns when the whole computer is offline, as that would have meant changing the VM's network.
