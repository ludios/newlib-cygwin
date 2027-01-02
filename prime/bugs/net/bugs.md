# Bugs found in winsup/cygwin/net.cc

[README.md](../README.md) explains this.

## gethostbyname2() takes DNAME, TXT and other DNS records for addresses, and overflows the heap

- Line 1131, high, ran on Windows.
- Problem: The first scan of the DNS answer counts only CNAME records and address records, but links every other record into the list, too. The second scan takes everything that is no CNAME for an address, so it returns garbage addresses, and writes more pointers, names and addresses than it has allocated. Whoever controls the DNS answer can thus overwrite the heap.
- Example: Any name below a DNAME, also with the default resolver of Windows: gethostbyname2 ("www.dname.sidnlabs.nl", AF_INET) returned an empty h_name and 96.93.16.0 as the first address, and 94.198.159.35, the right one, only after it. An answer with 1 A and 65 TXT records yields 66 addresses and a damaged heap block. Expected: only the A record.
- Fix: In the first scan of gethostby_helper(), add an "else continue;" after the branches for CNAME and for the requested type, so that other records are not linked.
- Run: `./run net/dname.c`
- Printed:

		BUG: with a DNAME, got  3.110.101.119, expected www.new.test 192.0.2.1

## getnameinfo() ignores the length of the service buffer and writes beyond it

- Line 3186, medium, ran on Windows.
- Problem: `<netdb.h>` declares hostlen and servlen as socklen_t (32 bits), but net.cc defines them as size_t (64 bits). servlen is the 6th argument, so it is on the stack, and the caller only writes the lower half of its slot. If the upper half still contains e.g. a part of a pointer, the length is huge: a service name that doesn't fit is written beyond the buffer, even if servlen is 0.
- Example: printf() with five pointers, then getnameinfo (sa, sizeof a, host, sizeof host, serv, 2, NI_NUMERICHOST | NI_NUMERICSERV) for port 12345. Actual: writes 6 bytes into the 2, and returns 0. Expected: EAI_OVERFLOW and at most 2 bytes.
- Fix: Define cygwin_getnameinfo() with "socklen_t hostlen" and "socklen_t servlen", as `<netdb.h>` declares it.
- Run: `./run net/gni.c`
- Printed:

		BUG: getnameinfo with servlen 2 for port 12345 wrote 6 bytes, and returned "Success", expected at most 2 bytes and EAI_OVERFLOW

## inet_pton() accepts invalid IPv6 and IPv4 addresses, and turns some into wrong ones

- Line 2632, medium, ran on Windows.
- Problem: The code is from BIND 4.9.4 and lacks later fixes. If "::" stands in an address that already has 8 groups, the loop that shifts the groups sets the second half to 0 instead of rejecting it. A single colon at the end, more than 4 digits in a group, and leading zeros or more than 3 digits in an IPv4 part are accepted, too.
- Example: inet_pton (AF_INET6, "1:2:3:4::5:6:7:8", a) returns 1 and gives 1:2:3:4::. "::1:", "1:2:3:4:5:6:7:8:", "::0000000001", and with AF_INET "192.168.010.001" return 1, too. Expected: 0 for all of them, as glibc returns.
- Fix: Add the checks of current BIND or glibc: return 0 if tp == endp when colonp is set, if the string ends after a single ':', if a group has more than 4 digits, and if an IPv4 part continues after a leading 0.
- Run: `./run net/pton.c`
- Printed:

		BUG: inet_pton ("1:2:3:4::5:6:7:8") = 1 1:2:3:4::, expected 0

## inet_ntop() with AF_INET writes one byte beyond a buffer that is one byte too short

- Line 2694, medium, ran on Windows.
- Problem: inet_ntop4() compares strlen (tmp) > size, and forgets the byte for the terminating 0. If the size is exactly the number of characters, strcpy() writes one byte behind the buffer, and the call succeeds.
- Example: inet_ntop (AF_INET, &addr, buf, 7) for 1.2.3.4. Actual: returns buf and sets buf[7] to 0. Expected: NULL with ENOSPC, and buf[7] unchanged.
- Fix: Compare strlen (tmp) >= size.
- Run: `./run net/ntop.c`
- Printed:

		BUG: inet_ntop with a size of 7 for 1.2.3.4 returned the buffer, and changed the 8th byte, expected NULL and ENOSPC

## getifaddrs() returns a wrong IPv6 netmask if the prefix is no multiple of 32

- Line 1879, medium, ran on Windows.
- Problem: The last 32-bit part of the mask is shifted in host byte order and never converted with htonl(), unlike for IPv4. So its bytes are in the wrong order.
- Example: getifaddrs() with an adapter that has fd00:1:2::1/48. Actual: ifa_netmask is ffff:ffff:0:ffff::. Expected: ffff:ffff:ffff::. To avoid changing the VM's network, the program replaces GetAdaptersAddresses() in its own process to report such an adapter.
- Fix: If prefix < 32, set s6_addr32[cnt] = htonl (UINT32_MAX << (32 - prefix)).
- Run: `./run net/mask6.c`
- Printed:

		BUG: getifaddrs: address fd00:1:2::1, netmask ffff:ffff:0:ffff::, expected ffff:ffff:ffff::

## sethostname() silently cuts the name off after 15 characters

- Line 795, medium, ran on Windows.
- Problem: The buffer for the name has MAX_COMPUTERNAME_LENGTH + 1 = 16 characters. That is the limit of NetBIOS names, but the function sets the DNS name of the computer, which may have 63. A longer name is truncated, and the call still returns 0.
- Example: sethostname ("database-server-27", 18) as an administrator, e.g. by "hostname database-server-27". Actual: returns 0, and gives Windows the name "database-server". Expected: the whole name, or an error. The program replaces SetComputerNameExW() in its own process, so that it doesn't change the VM.
- Fix: Use a buffer for 63 characters and the 0, and fail with EINVAL if the name is longer.
- Run: `./run net/sethostname.c`
- Printed:

		BUG: sethostname ("database-server-27", 18) = 0, and gave Windows the name "database-server", expected the whole name or an error

## inet_makeaddr() returns a wrong address for networks from 128.0.0.0 on

- Line 123, medium, ran on Windows.
- Problem: The function takes int arguments, while `<arpa/inet.h>` declares unsigned long. A whole network address of 128.0.0.0 or more is therefore negative, so it is smaller than IN_CLASSA_MAX, and only its last byte is used, as a class A network number.
- Example: inet_makeaddr (inet_network ("192.168.10.0"), 12). Actual: 0.0.0.12. Expected: 192.168.10.12, as with glibc.
- Fix: Define both parameters as in_addr_t, or as the unsigned long of the header, and compare unsigned.
- Run: `./run net/makeaddr.c`
- Printed:

		BUG: inet_makeaddr (inet_network ("192.168.10.0"), 12) = 0.0.0.12, expected 192.168.10.12

## gethostname() and uname() return non-ASCII computer names in the ANSI code page, not UTF-8

- Line 769, medium, ran on Windows.
- Problem: The name comes from GetComputerNameExA(), or GetNetworkParams(), which convert it to the ANSI code page of Windows. Programs expect the charset of their locale, which is UTF-8 by default. So the name is no valid string for them, and letters outside the code page become question marks.
- Example: gethostname() on a computer named MÜLLER-PC with code page 1252. Actual: the bytes 4d dc 4c ... Expected: 4d c3 9c 4c ..., i.e. MÜLLER-PC in UTF-8. The program replaces GetComputerNameExW(), on which GetComputerNameExA() is based, in its own process.
- Fix: Call GetComputerNameExW() and convert the name with sys_wcstombs().
- Run: `./run net/hostname-ansi.c`
- Printed:

		BUG: gethostname () = 0, name: 4d dc 4c 4c 45 52 2d 50 43 (9 chars), expected 4d c3 9c ... (MÜLLER-PC); code page 1252; uname: the same

## gethostbyname("") and getaddrinfo("") succeed and return the computer's own addresses

- Line 848, medium, ran on Windows.
- Problem: Winsock treats an empty name as the name of the local computer, and net.cc passes it on. So a program with an empty host name, e.g. from its configuration, connects to its own computer instead of reporting an error.
- Example: gethostbyname ("") returns WINVM with 10.0.2.15, and getaddrinfo ("", "80", &hints, &res) returns 0 with 10.0.2.15. Expected: NULL, and EAI_NONAME, as with glibc.
- Fix: Check for an empty name first: return EAI_NONAME from getaddrinfo(), and NULL with h_errno HOST_NOT_FOUND from gethostbyname().
- Run: `./run net/emptyhost.c`
- Printed:

		BUG: getaddrinfo ("") = 0 (Success) 10.0.2.15, expected EAI_NONAME (8)

## hstrerror() returns NULL for NETDB_INTERNAL, 0 and unknown values

- Line 1409, medium, ran on Windows.
- Problem: The function only knows the values 1 to 4. For all others it returns the NULL at the end of its table, and only herror() replaces that by a text. Programs that pass the result to strlen(), strcpy() or std::string crash.
- Example: gethostbyname2 ("", AF_INET) sets h_errno to -1, and then hstrerror (h_errno) returns NULL. Expected: "Resolver internal error", as with glibc and the BSDs. hstrerror (0) and hstrerror (5) return NULL, too.
- Fix: Move the switch for NETDB_INTERNAL, NETDB_SUCCESS and unknown values from cygwin_herror() to cygwin_hstrerror().
- Run: `./run net/hstrerror.c`
- Printed:

		BUG: hstrerror (-1) = NULL, expected a string

## if_nametoindex() doesn't know names like "{GUID}:1" from getifaddrs(), and never sets errno

- Line 2060, medium, ran on Windows.
- Problem: getifaddrs() and SIOCGIFCONF append ":1", ":2" etc. to the name for further IPv4 addresses of an adapter. if_nametoindex() compares the whole name with that of the adapter, so it returns 0 for these. On Linux, "eth0:1" gives the index of eth0, and an unknown name sets errno to ENODEV, which Cygwin doesn't do.
- Example: if_nametoindex (ifa->ifa_name) for the second IPv4 address of an adapter with index 5. Actual: 0, errno 0. Expected: 5. To avoid changing the VM's network, the program replaces GetAdaptersAddresses() in its own process to report such an adapter.
- Fix: Only compare the part of the name before a ':', and set errno to ENODEV before returning 0.
- Run: `./run net/alias.c`
- Printed:

		BUG: if_nametoindex ("{00000000-0000-0000-0000-000000000005}:1") = 0, errno 0, expected 5

## ioctl(SIOCGIFCONF) without a buffer fails, instead of returning the size that is needed

- Line 1973, medium, ran on Windows.
- Problem: netdevice(7) says that with ifc_req NULL, the call returns the necessary size in ifc_len. get_ifconf() instead fails with EINVAL if ifc_len is smaller than one struct ifreq, and with EFAULT otherwise, because it writes to address 0.
- Example: struct ifconf c = {0}; ioctl (s, SIOCGIFCONF, &c). Actual: -1, EINVAL. Expected: 0, and ifc_len is the size for all interfaces.
- Fix: If ifc_req is NULL and the request is SIOCGIFCONF, only count the interfaces, set ifc_len and return 0.
- Run: `./run net/sifconf.c`
- Printed:

		BUG: SIOCGIFCONF with ifc_req NULL = -1, errno 22, ifc_len 0, expected 0 and the size that is needed

## gethostbyname2() doesn't notice malformed DNS answers, and uses an address 4 GB behind them

- Line 1097, low, ran on Windows.
- Problem: complen is unsigned, so the two checks (complen = dn_skipname ()) < 0 are never true. After a failure, the code adds 4294967295 to the pointer, and reads there, which normally causes a fault. The function then returns NULL with EFAULT, but h_errno is 0 (no error), and the message is leaked.
- Example: A DNS answer whose header promises two records, but that has only one, followed by bytes like 0x50. Actual: NULL with h_errno 0. Expected: TRY_AGAIN, as the code intends, or NO_RECOVERY, as glibc sets.
- Fix: Make complen an int. Also check that the fixed part of each record and its data end before the end of the message.
- Run: `./run net/corrupt.c`
- Printed:

		BUG: malformed answer: gethostbyname2 returned NULL, h_errno 0 ((null)), errno 14, expected NULL and h_errno 2 or 3

## bindresvport() hangs in all processes after one was killed while using it

- Line 2278, low, ran on Windows.
- Problem: The function takes the last used port out of the memory that all Cygwin processes share, and leaves -1 there until next_free_port() has found another one. If the process ends in between, nobody restores the value. Then every later bindresvport(), and rresvport(), waits in an endless loop with yield(), until all Cygwin processes have ended.
- Example: A process with 8 threads that call bindresvport() is ended by SIGTERM or SIGKILL. Actual: bindresvport() in any other process never returns. Expected: a port. With one thread, this is rare: 60 kills didn't show it.
- Fix: Don't use the value as a lock: read it, find a port, and store the new one. Two processes that choose the same port are no problem, as bind() then fails with EADDRINUSE, and the loop goes on.
- Run: `T=60 ./run net/bindresvport.c`
- Printed:

		BUG: after 1 processes were ended by signal 15 in bindresvport, it hangs (for 10 s) in every process, expected a port

## bindresvport() gives up with EACCES if the next port is used exclusively

- Line 2299, low, ran on Windows.
- Problem: If a UDP socket has SO_REUSEADDR, and the port is in use by a socket without it, Winsock's bind() fails with WSAEACCES instead of WSAEADDRINUSE. The loop only goes on after EADDRINUSE and EINVAL, so the call fails although hundreds of ports are free.
- Example: A UDP socket is bound to port 700. Then another one with SO_REUSEADDR calls bindresvport(), and the search comes to 700. Actual: -1, EACCES. Expected: the next free port.
- Fix: Also continue the loop if errno is EACCES.
- Run: `./run net/resvacces.c`
- Printed:

		BUG: port 700 is in use, and call 324 of bindresvport returned -1, errno 13, expected 0 from all 510 calls

## accept() with a negative length overwrites memory behind the address, instead of failing with EINVAL

- Line 1279, low, ran on Windows.
- Problem: socklen_t is signed in Cygwin, and MIN (`*len`, ss_len) of a negative length is negative, which memcpy() takes for a huge size. It copies the stack over everything behind the buffer until it faults. The length comes from the program, e.g. from a variable that it forgot to set.
- Example: socklen_t l = -1; accept (s, peer, &l). Actual: -1 with EFAULT, and all 65519 bytes of the mapping behind the address are changed. Expected: -1 with EINVAL, and nothing is changed.
- Fix: In accept_worker(), read `*len` once, and fail with EINVAL if it is negative.
- Run: `./run net/acceptlen.c`
- Printed:

		BUG: accept () with a length of -1 = -1, errno 14, and changed 65519 bytes behind the 16 of a sockaddr_in, expected -1, errno 22 (EINVAL), 0 bytes

## gethostbyname(), gethostbyname2() and getaddrinfo() misread or reject valid notations of IPv4 addresses

- Line 846, low, ran on Windows.
- Problem: glibc reads numeric addresses with inet_aton(), and POSIX allows its notations for getaddrinfo(). Cygwin uses sscanf() with "%u", inet_pton(), and GetAddrInfoW() instead. So the first two take a leading 0 for decimal, and none of the three knows addresses with fewer than 4 parts.
- Example: gethostbyname ("010.0.0.1") returns 10.0.0.1, while inet_aton() and glibc say 8.0.0.1, and getaddrinfo() fails. For "127.1", all three fail. Expected: 127.0.0.1.
- Fix: Try cygwin_inet_aton() first in gethostbyname() and, for AF_INET, in gethostby_specials(). In getaddrinfo(), pass the address that it returns to GetAddrInfoW() in the usual notation.
- Run: `./run net/numeric.c`
- Printed:

		BUG: "010.0.0.1": gethostbyname 10.0.0.1, gethostbyname2 10.0.0.1, getaddrinfo failure, expected 8.0.0.1, as inet_aton

## SIOCGIFMTU and getifaddrs() say that the loopback interface has an MTU of -1

- Line 1923, low, ran on Windows.
- Problem: Windows reports 0xffffffff as the MTU of the loopback adapter, meaning that there is no limit. Cygwin stores that in an int, so programs get -1, e.g. as the size of a buffer.
- Example: ioctl (s, SIOCGIFMTU, &ifr) with the name of the loopback interface. Actual: 0, and ifr_mtu is -1. Expected: a positive number, such as the 65536 of Linux.
- Fix: If pap->Mtu is larger than INT_MAX, store 65536 instead, in both places that set ifa_mtu.
- Run: `./run net/mtu.c`
- Printed:

		BUG: SIOCGIFMTU {0FA9CF37-D921-11F1-B86A-806E6F6E6963} (loopback) = 0, MTU -1, expected a positive number

## getifaddrs(): ifa_dstaddr of an IPv6 address of a PPP adapter is an empty struct

- Line 1896, low, ran on Windows.
- Problem: For IPv6, the code copies the address to ifa_addr a second time, instead of to ifa_brddstaddr, and then lets ifa_dstaddr point to the latter. So programs get a struct sockaddr whose family is 0, e.g. for VPNs of Windows, which are PPP adapters.
- Example: getifaddrs() with a PPP adapter that has an IPv6 address. Actual: ifa_dstaddr->sa_family is 0. Expected: AF_INET6, or a NULL pointer. The program replaces GetAdaptersAddresses() in its own process to report such an adapter.
- Fix: Copy to ifp->ifa_brddstaddr, or leave ifa_dstaddr NULL for IPv6, as Windows doesn't tell the address.
- Run: `./run net/ppp6.c`
- Printed:

		BUG: getifaddrs: PPP adapter: sa_family of ifa_addr 23, of ifa_dstaddr 0, expected 23 or no ifa_dstaddr

## h_errno is shared by all threads, so other threads' lookups overwrite it

- Line 49, low, ran on Windows.
- Problem: h_errno is an ordinary global variable that the DLL exports, although gethostbyname() etc. return their results in memory of the thread. If two threads look up names, one can read the error of the other, or 0. On Linux and the BSDs, each thread has its own.
- Example: gethostbyname ("nosuchhost.invalid") sets h_errno to 1. Then another thread calls gethostbyname2 ("127.0.0.1", AF_INET). Actual: the first thread reads 0. Expected: 1.
- Fix: Keep the value in `_my_tls.locals`, export a function that returns its address, and define h_errno in `<netdb.h>` as a macro that calls it. Old programs can keep the exported variable, if it is set as well.
- Run: `./run net/herrno.c`
- Printed:

		BUG: gethostbyname returned NULL, h_errno 1, and after gethostbyname2 in another thread 0, expected 1

## What else was checked

I read all of net.cc and compared about 70,000 calls with glibc; each bug has a program that shows it with the unchanged DLL, and none is fixed upstream. These turned out to be no bugs or to be on purpose: inet_ntop() for IPv6, the IDN and v4-mapped options of getaddrinfo(), the "short" fields of servent and hostent, accept() inheriting O_NONBLOCK, and ENOTSOCK for O_PATH descriptors. find_winsock_errno() lacks a "return" before geterrno_from_win_error(), so Windows errors below 10000 always become EACCES, but I didn't report it, because I found no socket option or call that gives such an error. I could not settle whether Windows 11 ever reports a disconnected adapter without addresses, for which getifaddrs() computes a broadcast address but leaves ifa_broadaddr NULL.
