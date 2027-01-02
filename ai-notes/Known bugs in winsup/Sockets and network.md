# Sockets and network

[Known bugs in winsup](../Known%20bugs%20in%20winsup.md) explains this list.

## winsup/cygwin/fhandler/socket_inet.cc

[Programs and details](../../prime/bugs/fhandler-socket_inet/bugs.md)

- 1190 (high): poll() reports new connections as readable forever if another thread or process polls the listening socket. Fix: Set the events of the new socket to FD_WRITE alone, instead of wsock_events->events | FD_WRITE. Tried with a changed DLL: 0 of 800. Also reported for fhandler/socket_local.cc:1170. [acceptev.c]
- 1630 (medium): recvmsg() loops forever or returns a too large msg_controllen if the control buffer is too small. Fix: Limit msg_controllen to the size that the program passed, and shorten cmsg_len of the last message if it goes beyond that. The limit alone ended the hang with a changed DLL. [cmsgloop.c]
- 1966 (medium): sendmsg() fails with EINVAL if UDP_SEGMENT is the last control message, then splits later datagrams. Fix: Don't change the option of the socket at all. Leave the message in the copy of the control data, but with a DWORD as its value (cmsg_len = CMSG_LEN (4)), as WSASendMsg() takes the segment size per call. Tried with a changed DLL: this order then sends 3000 bytes. [gsocmsg.c]
- 1948 (medium): sendmsg() with UDP_SEGMENT splits the datagrams that other threads send at the same time. Fix: Pass the segment size to WSASendMsg() as a control message with a DWORD, instead of using setsockopt(). Tried with a changed DLL: all 2000 arrived whole. [gsorace.c]
- 1624 (medium): recvmsg() on a UDP socket fails with EFAULT if msg_controllen is 0 but msg_control isn't NULL. Fix: Pass NULL as Control.buf if msg_controllen is 0, as sendmsg() already does. (Tried.) [control0.c]
- 1430 (medium): recv() with MSG_WAITALL on a UDP socket fails with EOPNOTSUPP. Fix: Set waitall to false for sockets other than SOCK_STREAM, instead of failing. Also reported for fhandler/socket_local.cc:1280. [waitalludp.c]
- 1521 (medium): recvfrom() on a UDP socket fails with EFAULT if the buffer for the address is too small. Fix: In recvfrom() and recvmsg(), receive into a local sockaddr_storage, and copy as much of it as fits, like getsockname() does. Also reported for fhandler/socket_local.cc:1330. [fromlen.c]
- 626 (medium): recv(), send() and accept() on a nonblocking socket with FIOASYNC loop forever instead of failing with EAGAIN. Fix: Let the callers make the Winsock call first if async_io() is set. After WSAEWOULDBLOCK, return EAGAIN if the call is nonblocking, and otherwise wait a short time with cygwait(), which handles signals, before trying again. Also reported for fhandler/socket_local.cc:1122. [async.c]
- 1170 (medium): accept() in a child loops forever if the parent calls shutdown() on the listening socket. Fix: Keep the information that the socket was shut down in wsa_event, which all processes and duplicates share, or let accept4() fail with EINVAL if FD_CLOSE is set for a listening socket. Also in fhandler/socket_local.cc. [shutlisten.c]
- 1766 (medium): send() on a TCP socket never returns after SO_SNDBUF was set to 0. Fix: In setsockopt(), set wmem() to at least some minimum, such as Linux's 4608, if SO_SNDBUF is set to less. Also reported for fhandler/socket_local.cc:1638. [sndbuf0.c]
- 645 (medium): accept() ignores SO_RCVTIMEO, and connect() ignores SO_SNDTIMEO. Fix: Use rcvtimeo() for FD_ACCEPT and sndtimeo() for FD_CONNECT, too. Let connect() return EINPROGRESS after the timeout, without setting connect_failed. Also reported for fhandler/socket_local.cc:1122. [timeouts.c]
- 1662 (medium): read() of 0 bytes on a socket waits for data, and removes a datagram. Fix: Return at the start of fhandler_socket_wsock::read() if len is 0. recv() has to keep its behaviour. [read0.c]
- 144 (medium): connect(), sendto() and sendmsg() overflow the stack if the address length is larger than 128. Fix: At the start of get_inet_addr_inet(), fail with EINVAL if inlen is larger than sizeof (struct sockaddr_storage), or smaller than the address structure of the family. [addrlen.c]
- 1390 (medium): With SO_OOBINLINE, poll() and a waiting recv() don't notice an urgent byte. Fix: If oobinline is set, wait for FD_READ | FD_OOB, and look with SIOCATMARK before each WSARecv() in the loop which of them to read. Let peek_socket() in select.cc also look at FD_OOB for reading then. [oobinline.c]
- 939 (medium): An IPv6 server socket doesn't get IPv4 clients, because IPV6_V6ONLY is on by default. Fix: Set IPV6_V6ONLY to 0 in fhandler_socket_inet::socket() if af is AF_INET6. This is a visible change: a server that binds both :: and 0.0.0.0 without setting the option would then get EADDRINUSE, as on Linux. [v6only.c]
- 1064 (medium): connect() with AF_UNSPEC and sizeof (struct sockaddr) doesn't disconnect an IPv6 UDP socket. Fix: If reset is true, set namelen to the size of sockaddr_in or sockaddr_in6, depending on the family of the socket. Also reported for fhandler/socket_local.cc:975. [v6disconnect.c]
- 1179 (medium): accept() drops the client's connection if the descriptor table is full. Fix: Check for a free descriptor before calling ::accept(), and fail with EMFILE without taking the connection. Another thread can still take the last one afterwards, but that is rare. Also reported for fhandler/socket_local.cc:1160. [acceptfull.c]
- 1811 (medium): A blocking write() of 4 GiB or more to a socket returns the size modulo 4 GiB. Fix: Make "sum" an ssize_t, and also "ret" in recv_internal(), which has the same problem with MSG_WAITALL. Or limit each call to 0x7ffff000 bytes, as Linux does. Also in fhandler/socket_local.cc. [big.c]
- 1229 (medium): After a child has bound or connected a socket, getsockname() returns port 0 and listen() fails in the parent. Fix: After WSAEINVAL, try again with a new handle from DuplicateHandle(), which asks the kernel, as new_handle_if_connected() does for getpeername(). A new dup() in the parent gave the right port, and listen() worked with it. [childbind.c]
- 966 (medium): recv() on a connected UDP socket never fails with ECONNREFUSED if nobody listens on the port. Fix: Set SIO_UDP_CONNRESET to TRUE after a successful connect() of a datagram socket, and to FALSE after connect() with AF_UNSPEC. Turn WSAECONNRESET into ECONNREFUSED for datagram sockets (with a changed DLL, recv() failed at once with ECONNRESET). [udprefused.c]
- 2484 (medium): getsockopt() writes 4 bytes into a buffer of 1 byte for several options. Fix: Return all these values through one helper that copies MIN (`*optlen`, sizeof (int)) bytes and sets `*optlen` to that. Also reported for fhandler/socket_local.cc:1722. [optlen.c]
- 1691 (low): readv() and writev() on a socket cut buffer lengths of 4 GiB or more to 32 bits. Fix: For streams, limit the total to 0x7ffff000 bytes as Linux does: shorten the buffer that reaches the limit, and leave out those after it. Datagrams to send should fail with EMSGSIZE. Also in fhandler/socket_local.cc. [iov4g.c]
- 2616 (low): getsockopt(IPV6_V6ONLY) on a UDP or raw socket only sets one byte of the int. Fix: Set onebyte for IPPROTO_IPV6 and IPV6_V6ONLY if Winsock returned a length of 1. [v6onlyopt.c]
- 1738 (low): sendmsg() with msg_iovlen 0 on a UDP socket returns 0, but sends nothing. Fix: In sendmsg(), use one empty WSABUF if msg_iovlen is 0 and the socket isn't a stream. Also in fhandler/socket_local.cc. [iovlen0.c]
- 1037 (low): bind() of a used UDP port fails with EACCES, and a failed bind() makes SO_REUSEADDR impossible. Fix: In bind(), turn WSAEACCES into EADDRINUSE for datagram sockets with SO_REUSEADDR, and set SO_EXCLUSIVEADDRUSE back to 0 if ::bind() fails. [udpreuse.c]
- 1598 (low): recvfrom() and recvmsg() on a TCP socket return an address length of 16 without an address. Fix: For SOCK_STREAM, set namelen and dwFlags of the WSAMSG to 0 before returning from recv_internal(). Ignore the address in sendto() and sendmsg() on stream sockets, as Linux does. [tcpname.c]
- 1837 (low): After the peer has reset a TCP connection, write() never raises SIGPIPE. Fix: Remember that a call has already failed with ECONNRESET on this stream socket, and from then on treat the error like ECONNABORTED and ESHUTDOWN: EPIPE and SIGPIPE. [sigpipe.c]
- 1183 (low): Sockets from accept() don't inherit SO_RCVTIMEO, SO_SNDTIMEO and SO_OOBINLINE. Fix: Copy rcvtimeo(), sndtimeo() and oobinline to the new fhandler in accept4(). Also in fhandler/socket_local.cc. [inherit.c]
- 2707 (low): ioctl(FIONREAD) on a UDP socket returns the size of all waiting datagrams together. Fix: For datagram sockets, if the result isn't 0, get the size of the first datagram with WSARecv() and MSG_PEEK into a buffer of 64 KiB. [fionread.c]
- 1783 (low): send() on a UDP socket without a peer fails with ENOTCONN instead of EDESTADDRREQ. Fix: In send_internal(), change WSAENOTCONN to WSAEDESTADDRREQ for sockets other than SOCK_STREAM if no address was given. [destaddr.c]
- 2729 (low): sockatmark() and ioctl(SIOCATMARK) fail without setting errno. Fix: Call set_winsock_errno() if ioctlsocket() or WSAAsyncSelect() returns SOCKET_ERROR. [atmark.c]

## winsup/cygwin/fhandler/socket_local.cc

[Programs and details](../../prime/bugs/fhandler-socket_local/bugs.md)

- 725 (high): close() with unread data destroys the answer that the peer hasn't read yet. Fix: In close() of a connected stream socket, if NtQueryObject() says that this is the last handle (HandleCount 1), call shutdown (SD_SEND), and read and discard what has already arrived, without waiting for more, before closing. (Tried with a changed DLL: 50 of 50 answers arrived.) [answer.c]
- 1453 (high): Datagrams get lost without an error if the receiver is slower than the sender. Fix: Setting SO_RCVBUF to some MB in socket() and socketpair() makes it much rarer: with 8 MB, all 2000 arrived. Making it impossible needs something other than UDP. [datagrams.c]
- 455 (medium): A signal during accept() makes it fail with ECONNABORTED, and the client is refused. Fix: In the four loops of af_local_recv_secret() etc., go on if recvfrom() or sendto() fails with EINTR, because the handler has already run. (Tried with a changed DLL: none of 2500 and 1208 connections were lost.) [eintr.c]
- 1067 (medium): connect() fails with ECONNREFUSED after 2 s if the server's backlog is full. Fix: Always call ::listen (get_socket (), SOMAXCONN), because connect() waits for accept() anyway. (Tried with a changed DLL: 20 of 20 clients could connect.) [backlog.c]
- 1363 (medium): recvmsg() never reports MSG_TRUNC for a datagram that it has cut off. Fix: At the end of recv_internal(), set wsamsg->dwFlags to MSG_TRUNC if the error was WSAEMSGSIZE, and to 0 otherwise. (Tried.) [trunc.c]
- 1434 (medium): connect() and sendto() to a datagram socket succeed although its server has ended. Fix: For a file of type 'd', look for the port in GetUdpTable(), as connect_syslogd() in syslog.cc already does, at least in connect(), and fail with ECONNREFUSED if it is missing. [stale.c]
- 873 (low): After bind() has failed once, the socket can't be bound to another name. Fix: Ignore WSAEINVAL from ::bind () if get_sun_path () is still NULL, and go on with the port that the socket already has. (Tried.) [rebind.c]
- 91 (low): connect() and sendto() ignore the length of the name, and bind() refuses one-character names. Fix: Copy at most MIN (inlen - 2, UNIX_PATH_MAX) characters of the name into a local buffer with a NUL, as bind() does, also for set_peer_sun_path (). In bind(), only refuse len < 1 and an empty name. (Tried.) [length.c]
- 920 (low): Two bind() calls for one name at the same time: one fails with EEXIST, not EADDRINUSE. Fix: Check for status == STATUS_OBJECT_NAME_COLLISION instead of io.Information == FILE_EXISTS. (Tried.) [eexist.c]
- 722 (low): A socket's file opened with O_PATH breaks poll() and makes fork() print errors. Fix: Override fixup_after_fork () and fixup_after_exec () in fhandler_socket_local, and call those of fhandler_base if O_PATH is set. Let poll() return POLLNVAL and select() EBADF for O_PATH descriptors. [opath.c]
- 395 (low): If the table of sockets is almost full, each failed socketpair() blocks a slot for good. Fix: If fh_out->set_socket_handle () fails, call fhandler_socket_wsock::close () for the first socket instead of only closing insock. (Tried.) [pairleak.c]
- 1505 (low): Each connect() of a datagram socket leaks the name of the last peer. Fix: Free the old string after storing the new one. Another thread might be in getpeername() with the old one, so either take a lock, or use a fixed buffer of UNIX_PATH_MAX bytes in the fhandler. [leak.c]
- 1434 (low): sendto() from a datagram socket to the name of a stream socket succeeds. Fix: In sendto() and sendmsg(), pass &type to get_inet_addr_local (), and fail with EPROTOTYPE if it isn't the type of the socket. [dgtype.c]
- 1293 (low): After shutdown (SHUT_RD), data that had already arrived can't be read. Fix: Don't call Winsock's shutdown() with SD_RECEIVE for these sockets, only note it, and let recv_internal() return 0 only if nothing is there (MSG_DONTWAIT). [shutrd.c]
- 244 (low): socket() and socketpair() refuse the protocol PF_UNIX. Fix: Accept PF_UNIX, too, in the checks in lines 244 and 294, and always pass 0 to Winsock. [protocol.c]
- Listed elsewhere: 1170 (fhandler/socket_inet.cc:1190, acceptev.c), 1122 (fhandler/socket_inet.cc:626, async.c), 1638 (fhandler/socket_inet.cc:1766, sndbuf0.c), 1122 (fhandler/socket_inet.cc:645, timeouts.c), 1160 (fhandler/socket_inet.cc:1179, acceptfull.c), 1722 (fhandler/socket_inet.cc:2484, optlen.c), 1330 (fhandler/socket_inet.cc:1521, fromlen.c), 1280 (fhandler/socket_inet.cc:1430, waitalludp.c), 975 (fhandler/socket_inet.cc:1064, v6disconnect.c).

## winsup/cygwin/net.cc

[Programs and details](../../prime/bugs/net/bugs.md)

- 3186 (medium): getnameinfo() ignores the length of the service buffer and writes beyond it. Fix: Define cygwin_getnameinfo() with "socklen_t hostlen" and "socklen_t servlen", as `<netdb.h>` declares it. [gni.c]
- 2632 (medium): inet_pton() accepts invalid IPv6 and IPv4 addresses, and turns some into wrong ones. Fix: Add the checks of current BIND or glibc: return 0 if tp == endp when colonp is set, if the string ends after a single ':', if a group has more than 4 digits, and if an IPv4 part continues after a leading 0. [pton.c]
- 2694 (medium): inet_ntop() with AF_INET writes one byte beyond a buffer that is one byte too short. Fix: Compare strlen (tmp) >= size. [ntop.c]
- 1879 (medium): getifaddrs() returns a wrong IPv6 netmask if the prefix is no multiple of 32. Fix: If prefix < 32, set s6_addr32[cnt] = htonl (UINT32_MAX << (32 - prefix)). [mask6.c]
- 795 (medium): sethostname() silently cuts the name off after 15 characters. Fix: Use a buffer for 63 characters and the 0, and fail with EINVAL if the name is longer. [sethostname.c]
- 123 (medium): inet_makeaddr() returns a wrong address for networks from 128.0.0.0 on. Fix: Define both parameters as in_addr_t, or as the unsigned long of the header, and compare unsigned. [makeaddr.c]
- 769 (medium): gethostname() and uname() return non-ASCII computer names in the ANSI code page, not UTF-8. Fix: Call GetComputerNameExW() and convert the name with sys_wcstombs(). [hostname-ansi.c]
- 848 (medium): gethostbyname("") and getaddrinfo("") succeed and return the computer's own addresses. Fix: Check for an empty name first: return EAI_NONAME from getaddrinfo(), and NULL with h_errno HOST_NOT_FOUND from gethostbyname(). [emptyhost.c]
- 1409 (medium): hstrerror() returns NULL for NETDB_INTERNAL, 0 and unknown values. Fix: Move the switch for NETDB_INTERNAL, NETDB_SUCCESS and unknown values from cygwin_herror() to cygwin_hstrerror(). [hstrerror.c]
- 2060 (medium): if_nametoindex() doesn't know names like "{GUID}:1" from getifaddrs(), and never sets errno. Fix: Only compare the part of the name before a ':', and set errno to ENODEV before returning 0. [alias.c]
- 1973 (medium): ioctl(SIOCGIFCONF) without a buffer fails, instead of returning the size that is needed. Fix: If ifc_req is NULL and the request is SIOCGIFCONF, only count the interfaces, set ifc_len and return 0. [sifconf.c]
- 2299 (low): bindresvport() gives up with EACCES if the next port is used exclusively. Fix: Also continue the loop if errno is EACCES. [resvacces.c]
- 1279 (low): accept() with a negative length overwrites memory behind the address, instead of failing with EINVAL. Fix: In accept_worker(), read `*len` once, and fail with EINVAL if it is negative. [acceptlen.c]
- 846 (low): gethostbyname(), gethostbyname2() and getaddrinfo() misread or reject valid notations of IPv4 addresses. Fix: Try cygwin_inet_aton() first in gethostbyname() and, for AF_INET, in gethostby_specials(). In getaddrinfo(), pass the address that it returns to GetAddrInfoW() in the usual notation. [numeric.c]
- 1923 (low): SIOCGIFMTU and getifaddrs() say that the loopback interface has an MTU of -1. Fix: If pap->Mtu is larger than INT_MAX, store 65536 instead, in both places that set ifa_mtu. [mtu.c]
- 1896 (low): getifaddrs(): ifa_dstaddr of an IPv6 address of a PPP adapter is an empty struct. Fix: Copy to ifp->ifa_brddstaddr, or leave ifa_dstaddr NULL for IPv6, as Windows doesn't tell the address. [ppp6.c]
- 49 (low): h_errno is shared by all threads, so other threads' lookups overwrite it. Fix: Keep the value in `_my_tls.locals`, export a function that returns its address, and define h_errno in `<netdb.h>` as a macro that calls it. Old programs can keep the exported variable, if it is set as well. [herrno.c]

## winsup/cygwin/netdb.cc

[Programs and details](../../prime/bugs/netdb/bugs.md)

- 233 (medium): setservent(0) after setservent(1) closes the stream, but getservent() and endservent() go on using it. Fix: In both functions, always assign: svc_file = stay_open ? open_services_file () : NULL; and the same for proto_file. [setservent0.c]
- 281 (medium): endservent() and setservent() clear the entry that getservent() has returned. Fix: Remove the calls of free_servent() and free_protoent() from the set...ent() and end...ent() functions. getservent() and getprotoent() already free the old entry before they read the next one. [afterend.c]
- 189 (medium): getservent() and getprotoent() crash on a line without a port, protocol or number. Fix: If port, the '/' in it, or the protocol's number is missing, free the line and continue with the next one, as the code already does for a line without a name. [badline.c]
- 33 (low): setservent(1) and setprotoent(1) leak their file descriptor into programs started with exec. Fix: Open the file with the mode "rte" instead of "rt". [cloexec.c]

## winsup/cygwin/libc/minires.c

[Programs and details](../../prime/bugs/libc-minires/bugs.md)

- 270 (high): res_query() in several threads fails, and can replace the program's stdin with a socket. Fix: Give each thread its own state: let `__res_state()` return a struct in the thread's local storage (`_my_tls.locals`), and use it in the functions without "n", too. Static initialization of sockfd to -1 would also protect stdin. [threads.c]
- 473 (medium): res_query() keeps its socket open and later uses or closes a stranger's descriptor. Fix: Call res_nclose(statp) at the end of res_nsend(), on every way out, and keep errno. Then the check of the pid isn't needed anymore. [keptsocket.c]
- 950 (medium): dn_comp() writes a NULL pointer behind the end of the caller's array of names. Fix: Record a name only if &dnptrs[i + 1] < lastdnptr. [dnptrs.c]
- 798 (medium): res_search() doesn't try the search list after NO_DATA or SERVFAIL for the bare name. Fix: Go on with the search list also after NO_DATA and TRY_AGAIN, both before and in the loop. At the end, report NO_DATA or TRY_AGAIN if any of the names gave that. [search.c]
- 516 (medium): res_query() fails if one of several name servers doesn't help, without asking the next one. Fix: Loop statp->retry * statp->nscount times. After a failed sendto(), SERVFAIL, REFUSED or NOTIMP, go on with the next server, and report the error only at the end. [servers.c]
- 524 (medium): res_query() fails in programs that have more than about 1088 open descriptors. Fix: Use poll() with the one descriptor instead of cygwin_select(). [manyfds.c]
- 535 (medium): res_query() fails with EINTR if any signal handler runs while it waits. Fix: If waiting fails with EINTR, wait again for the rest of the timeout. read() in get_tcp_buf() needs the same. [eintr.c]
- 346 (medium): res_close() closes stdin if the program hasn't looked up anything. Fix: Return from res_close() at once if RES_INIT isn't set in res.options. [resclose.c]
- 608 (medium): res_send() returns -1 instead of the answer if a name or record doesn't exist. Fix: Let res_nsend() return rslt for every answer that matches the query, and move the switch that sets res_h_errno to res_nquery(). [rcodes.c]
- 572 (medium): res_send() rejects the answer if the query has an OPT record. Fix: Compare only the name, type and class of the question (length from dn_skipname() plus QFIXEDSZ), and ignore the case of letters. [opt.c]
- 455 (low): res_send() for the root name "." always fails in the default configuration. Fix: In res_nsend(), pass "." to os_query if DomName is empty. [rootname.c]
- 659 (low): res_mkquery() always asks for recursion, even without RES_RECURSE. Fix: Set RD only if RES_RECURSE is set. Call res_ninit() first if RES_INIT isn't set, so that the default options are there. [recurse.c]
- 950 (low): dn_comp() writes a wrong name if an earlier one is beyond offset 16383. Fix: Record a name only if cptr - dnptrs[0] < 0x4000. [ptroffset.c]
- 480 (low): res_query() crashes with a division by zero if there is no name server. Fix: In res_nsend(), behind the part for os_query, return -1 with NETDB_INTERNAL and errno ESRCH if nscount <= 0. [noserver.c]

## winsup/cygwin/libc/minires-os-if.c

[Programs and details](../../prime/bugs/libc-minires-os-if/bugs.md)

- 266 (medium): res_query() writes up to 12 bytes behind a small answer buffer. Fix: Pass AnsLength - HFIXEDSZ - QFIXEDSZ instead of AnsLength - 4 to dn_comp(). Verified with a changed DLL. [overflow.c]
- 170 (medium): res_query() returns Windows structures instead of record data for TLSA, NAPTR, DS, DNSKEY. Fix: Add cases to write_record() for the types that have a structure in windns.h (at least NAPTR, DNAME, DS, RRSIG, NSEC, DNSKEY, DHCID, NSEC3, NSEC3PARAM, TLSA), which write their fields in network byte order and their names with PUTDOMAIN without compression. Keep the default case for the rest. [rdata.c]
- 209 (medium): Signals, even SIGKILL, wait until DnsQuery_A() returns, 11 s without a DNS server. Fix: Run DnsQuery in a helper thread (cygthread), or use DnsQueryEx() with a callback and DnsCancelQuery(), and wait for it with cygwait(), which handles signals and thread cancellation. Also in net.cc. [signals.c]
- 199 (medium): The answer of res_send() has the two bytes of the query's id swapped. Fix: Read the id in network byte order: Id = AnsPtr[0] << 8 | AnsPtr[1]. Verified with a changed DLL. [sendid.c]
- 209 (medium): res_query() mangles UTF-8 in TXT records and names, and in the name it asks for. Fix: Call DnsQuery_UTF8() instead of DnsQuery_A(), and add it to autoload.cc. Verified with a changed DLL; bytes that aren't valid UTF-8 still get converted. [utf8.c]
- 246 (low): h_errno is NO_RECOVERY instead of TRY_AGAIN if the DNS server can't be reached. Fix: Map WSAECONNRESET, WSAENETUNREACH and WSAEHOSTUNREACH to TRY_AGAIN, like ERROR_TIMEOUT. DNS_ERROR_NO_DNS_SERVERS probably belongs there, too. [unreachable.c]
- 38 (low): res_query() returns too small a length when the last name doesn't fit. Fix: Add strlen(d) + 2 in PUTDOMAIN if dn_comp() fails. Verified with a changed DLL. [truncated.c]
- 328 (low): Non-ASCII DNS suffixes in the registry: the search list gets garbage from the stack. Fix: Make the array in->Length / 2 * 3 + 1 bytes long, and convert to UTF-8 regardless of the locale, e.g. with WideCharToMultiByte (CP_UTF8, ...), then terminate it. Verified with a changed DLL. [searchlist.c]
- 254 (low): res_query() for a NULL record returns an empty answer as success. Fix: If pQueryResultsSet is NULL after success, set res_h_errno to NO_DATA and return -1. Verified with a changed DLL. [nullrr.c]
- 476 (low): res_init() uses 255.255.255.255 as DNS server if Windows knows none. Fix: Compare with INADDR_NONE instead of 0 in both places, as get_resolv() in minires.c does. [nodns.c]

## winsup/cygwin/libc/inet_network.c

[Programs and details](../../prime/bugs/libc-inet_network/bugs.md)

- 93 (medium): inet_network() accepts a last part above 255, and stores a fifth part behind its array. Fix: Move `if (pp >= parts + 4 || val > 0xffU) return (INADDR_NONE);` from inside `if (*cp == '.')` to just before it, as FreeBSD did. Also return INADDR_NONE at the top of the digit loop if val > 0xffU, as glibc does, so that val can't wrap around. [range.c]
- 98 (low): inet_network() ignores any text after the first white space. Fix: Replace the check with `while (isspace(*cp&0xff)) cp++; if (*cp) return (INADDR_NONE);`, as glibc does. [trailing.c]
- 71 (low): inet_network() accepts "0x" without any hex digit as 0. Fix: In line 71, write `digit = 0, base = 16, cp++;`, as glibc does. [hex0x.c]

## winsup/cygwin/libc/rexec.cc

[Programs and details](../../prime/bugs/libc-rexec/bugs.md)

- 139 (medium): rexec() overflows a static buffer if ~/.netrc contains a word of more than 103 characters. Fix: In both loops of token(), only store a character while cp < tokval + sizeof tokval - 1. A cut password must not be sent silently, so either make the buffer much larger and give up on longer words with a message, or let it grow. [longtoken.c]
- 353 (medium): rexec() leaks the socket's descriptor if it can't connect. Fix: Call close (s) between the perror (hp->h_name) and the return (-1), and keep errno. [fdleak.c]
- 331 (medium): rexec() to localhost ignores the entry "machine localhost" in ~/.netrc. Fix: Pass the caller's `*ahost` to ruserpass() as well, before it is replaced, and accept an entry that matches either name. [localhost.c]
- 249 (low): rexec() misses the password in ~/.netrc after 16 macros in all calls together. Fix: Remove macros, macbuf and macnum, and let case MACDEF just skip everything up to the next empty line. Setting macnum = 0 at the start of ruserpass() would be enough for the repeated calls. [macros.c]
- 225 (low): rexec() never frees the login and the password that it read from ~/.netrc. Fix: Remember the caller's name and pass at the start, and free those that ruserpass() replaced, after sending them and on each error path. [memleak.c]

## winsup/cygwin/syslog.cc

[Programs and details](../../prime/bugs/syslog/bugs.md)

- 279 (high): syslog() kills the program with SIGPIPE after a restart of a syslogd that uses a stream socket. Fix: Send with cygwin_sendmsg (syslogd_sock, &msg, MSG_NOSIGNAL) instead of writev(), in both places. A trial DLL with that passed the test; the first message after the restart still gets lost, because TCP accepts it. [sigpipe.c]
- 283 (high): After a restart of a syslogd with a datagram socket, running programs lose all messages silently. Fix: Look at /dev/log again for each message unless the connection is a stream: change `if (syslogd_inited == not_inited)` in try_connect_syslogd() to `if (syslogd_inited != inited_stream)`. A trial DLL with that passed the test. [dgram-restart.c]
- 138 (high): syslog() crashes if the program has no free descriptor. Fix: Build the message with vasprintf() and remove class pass_handler, which needs no descriptor at all. Only moving the NULL check before setbuf() would stop the crash but still lose the message. [emfile.c]
- 332 (medium): syslog() replaces the "%m" inside "%%m", which garbles the message or crashes. Fix: Skip both characters of "%%" in the loops at lines 331 and 345; a trial DLL with that passed the test. Or remove both loops, because newlib's vfprintf() knows %m itself, if errno is set to the value at entry before each call. [percent.c]
- 267 (medium): If no syslogd runs at the first syslog(), the program never uses one that starts later. Fix: Call connect_syslogd() for each message unless syslogd_inited is inited_stream, which a trial DLL showed to work. closelog() should also set not_inited whatever syslogd_sock is. [late.c]
- 266 (medium): After pthread_cancel() of a thread that waits in syslog(), all other threads hang in syslog(). Fix: Release the lock in a handler set with pthread_cleanup_push() around the connecting and sending, as glibc does. [cancel.c]
- 283 (medium): After a program closed all its descriptors, syslog() loses messages or writes them into its files. Fix: Send with cygwin_sendmsg(), which fails with ENOTSOCK for a file, and reconnect after a failure with datagram sockets, too. If the error was EBADF or ENOTSOCK, don't close the old number, because it isn't the log's anymore. [closed-fds.c]
- 400 (medium): openlog() with a non-ASCII name garbles or loses all messages if setlocale() wasn't called. Fix: Keep the name as the multibyte string that openlog() got and print it with "%s". Convert it to wchar_t only for RegisterEventSourceW(). [ident.c]
- 56 (low): openlog() in one thread while another is in syslog() uses freed memory and overflows the stack. Fix: Take the same lock in openlog(), and in vsyslog() while it uses syslog_globals. Or let vsyslog() copy the name and the options under the lock first. [openlog-race.c]
- 62 (low): openlog() ignores LOG_NDELAY, so syslog() after chroot() doesn't reach syslogd. Fix: If logopt has LOG_NDELAY, take try_connect_guard in openlog() and call connect_syslogd() if there is no connection yet. Later messages must then keep using that socket if /dev/log can't be found anymore. [ndelay.c]
- 268 (low): The first syslog() changes errno if no syslogd runs. Fix: Put `save_errno save;` at the beginning of connect_syslogd(), or of vsyslog() after the error text for %m has been fetched. [errno.c]
