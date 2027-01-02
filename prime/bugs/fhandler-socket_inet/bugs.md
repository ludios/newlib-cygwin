# Bugs found in winsup/cygwin/fhandler/socket_inet.cc

[README.md](../README.md) explains this.

## poll() reports new connections as readable forever if another thread or process polls the listening socket

- Line 1190, high, ran on Windows.
- Problem: accept4() copies the recorded events of the listening socket into the new socket. If another thread or process has just recorded FD_ACCEPT there, because the next connection is already waiting, the new socket gets FD_ACCEPT, too. Nothing ever clears it, so poll() and select() always report POLLIN for that connection.
- Example: One thread or process polls a listening socket while another one calls accept() and several clients are waiting. Then poll(new, POLLIN) returns 1 at once and recv() fails with EAGAIN, again and again (a busy loop, or a hang with a blocking recv()). Expected: 0 until data arrives.
- Fix: Set the events of the new socket to FD_WRITE alone, instead of wsock_events->events | FD_WRITE. Tried with a changed DLL: 0 of 800.
- Also in: fhandler/socket_local.cc
- Run: `./run fhandler-socket_inet/acceptev.c`
- Printed:

		BUG: poll() says POLLIN for 732 of 800 new connections without data, expected 0

## Nonblocking send() spins forever, even after SIGKILL, once the peer has called shutdown(SHUT_WR)

- Line 1806, high, ran on Windows.
- Problem: If the send buffer is full, send_internal() waits for FD_WRITE or FD_CLOSE. FD_CLOSE stays set from the moment the peer has half-closed the connection, so the wait ends at once without an error, and the loop tries again forever. It ignores O_NONBLOCK, MSG_DONTWAIT and SO_SNDTIMEO, uses a whole CPU, and no signal gets through, not even SIGKILL.
- Example: The client sends its request, calls shutdown(fd, SHUT_WR) and reads slowly. The server's nonblocking send() never returns once the buffers are full, which stops its event loop. Expected: EAGAIN. Unix domain sockets (socketpair()) do the same.
- Fix: If WSASendTo() still fails with WSAEWOULDBLOCK after FD_CLOSE has ended the wait once, wait for FD_WRITE alone from then on (with a changed DLL, that gives EAGAIN). A blocking send() should then also try again from time to time, in case the peer resets the connection.
- Run: `./run fhandler-socket_inet/halfclose.c`
- Printed:

		BUG: nonblocking send() doesn't return within 5 s, expected EAGAIN; SIGKILL doesn't end it

## recvmsg() loops forever or returns a too large msg_controllen if the control buffer is too small

- Line 1630, medium, ran on Windows.
- Problem: If the control messages don't fit, Windows returns the size that would be needed in Control.len, and recvmsg() stores it in msg_controllen. Its own loop over the messages, and the program's, then read behind the buffer. If there are zeros there, cmsg_len is 0 and CMSG_NXTHDR() stays at the same place, so recvmsg() never returns, and not even SIGKILL ends the process.
- Example: On a UDP socket with IP_PKTINFO and IP_RECVTTL enabled, recvmsg() with a zeroed control buffer that only has space for the first message hangs. Expected: 5 bytes, MSG_CTRUNC, and msg_controllen not larger than the buffer. Without zeros behind it, msg_controllen is 48 for a buffer of 24 bytes.
- Fix: Limit msg_controllen to the size that the program passed, and shorten cmsg_len of the last message if it goes beyond that. The limit alone ended the hang with a changed DLL.
- Run: `./run fhandler-socket_inet/cmsgloop.c`
- Printed:

		BUG: recvmsg() doesn't return within 5 s, although a datagram is there; SIGKILL doesn't end it

## sendmsg() fails with EINVAL if UDP_SEGMENT is the last control message, then splits later datagrams

- Line 1966, medium, ran on Windows.
- Problem: After removing the UDP_SEGMENT message, the loop looks at the same address again. If that was the last message and others come before it, nothing is left there, so the length check fails with EINVAL. This returns without restoring the socket's segment size, so from then on all larger datagrams of the socket are split.
- Example: sendmsg() of 3000 bytes with the control messages IP_PKTINFO and UDP_SEGMENT (1000), in this order. Actual: EINVAL, and a following plain sendto() of 2500 bytes arrives in pieces of 1000. Expected: 3000, and a datagram of 2500.
- Fix: Don't change the option of the socket at all. Leave the message in the copy of the control data, but with a DWORD as its value (cmsg_len = CMSG_LEN (4)), as WSASendMsg() takes the segment size per call. Tried with a changed DLL: this order then sends 3000 bytes.
- Run: `./run fhandler-socket_inet/gsocmsg.c`
- Printed:

		BUG: sendmsg() returned -1, expected 3000; the next datagram has 1000 bytes, expected 2500

## sendmsg() with UDP_SEGMENT splits the datagrams that other threads send at the same time

- Line 1948, medium, ran on Windows.
- Problem: For a UDP_SEGMENT control message, sendmsg() sets this option for the whole socket, sends, and sets the old value again. Everything that other threads, descriptors or processes send with the socket in between gets split, too. If two threads do this at once, a wrong old value may also stay set.
- Example: One thread calls sendmsg() with UDP_SEGMENT 1000, another one sendto() with 3000 bytes on the same socket. Most of the latter arrive as three datagrams. Expected: each one arrives whole, as on Linux.
- Fix: Pass the segment size to WSASendMsg() as a control message with a DWORD, instead of using setsockopt(). Tried with a changed DLL: all 2000 arrived whole.
- Run: `./run fhandler-socket_inet/gsorace.c`
- Printed:

		BUG: 510 datagrams of 3000 bytes arrived whole, 4470 pieces of others, expected 2000 and 0; UDP_SEGMENT is 0

## recvmsg() on a UDP socket fails with EFAULT if msg_controllen is 0 but msg_control isn't NULL

- Line 1624, medium, ran on Windows.
- Problem: WSARecvMsg() refuses a control buffer with a length of 0 whose pointer isn't NULL, and recvmsg() passes the pointer on as it is. FD_READ has already been cleared then, so poll() and recv() don't see the datagram until another one arrives. This also hits programs that use the same msghdr again after a datagram without control messages, which has set msg_controllen to 0.
- Example: msg_control = buffer, msg_controllen = 0, then recvmsg() while a datagram of 5 bytes is there. Actual: -1 with EFAULT, then poll(POLLIN) = 0. Expected: 5.
- Fix: Pass NULL as Control.buf if msg_controllen is 0, as sendmsg() already does. (Tried.)
- Run: `./run fhandler-socket_inet/control0.c`
- Printed:

		BUG: recvmsg() = -1, Bad address; expected 5

## recv() with MSG_WAITALL on a UDP socket fails with EOPNOTSUPP

- Line 1430, medium, ran on Windows.
- Problem: recv_internal() refuses MSG_WAITALL for everything but stream sockets. On Linux, the flag has no effect for datagrams (recv(2)). Many UDP example programs pass it to recvfrom().
- Example: recv(udp, buf, 10, MSG_WAITALL) while a datagram of 5 bytes is there. Actual: -1 with EOPNOTSUPP. Expected: 5.
- Fix: Set waitall to false for sockets other than SOCK_STREAM, instead of failing.
- Also in: fhandler/socket_local.cc
- Run: `./run fhandler-socket_inet/waitalludp.c`
- Printed:

		BUG: recv() = -1, Operation not supported; expected 5

## recvfrom() on a UDP socket fails with EFAULT if the buffer for the address is too small

- Line 1521, medium, ran on Windows.
- Problem: WSARecvFrom() and WSARecvMsg() fail if the address doesn't fit, but POSIX wants it to be cut off. This also happens if a program forgets to set fromlen and it is 0, which works on Linux. FD_READ has already been cleared then, so poll() and recv() don't see the datagram until another one arrives.
- Example: recvfrom() with fromlen = 8 while a datagram of 5 bytes is there. Actual: -1 with EFAULT, then poll(POLLIN) = 0. Expected: 5, and fromlen 16.
- Fix: In recvfrom() and recvmsg(), receive into a local sockaddr_storage, and copy as much of it as fits, like getsockname() does.
- Also in: fhandler/socket_local.cc
- Run: `./run fhandler-socket_inet/fromlen.c`
- Printed:

		BUG: recvfrom() = -1, Bad address, length 8; expected 5 and 16

## recv(), send() and accept() on a nonblocking socket with FIOASYNC loop forever instead of failing with EAGAIN

- Line 626, medium, ran on Windows.
- Problem: With FIOASYNC, wait_for_events() returns 0 at once, as if something had happened. The loops in recv_internal(), send_internal() and accept4() then call Winsock again and again while it says WSAEWOULDBLOCK. This uses a whole CPU, even for a nonblocking socket, and no signal gets through, not even SIGKILL.
- Example: fcntl(fd, F_SETFL, O_NONBLOCK), ioctl(fd, FIOASYNC, &on), then recv() with nothing to read, which is how a SIGIO handler reads until EAGAIN. Actual: recv() never returns. Expected: EAGAIN. poll() also returns 0 for such a socket although data is there.
- Fix: Let the callers make the Winsock call first if async_io() is set. After WSAEWOULDBLOCK, return EAGAIN if the call is nonblocking, and otherwise wait a short time with cygwait(), which handles signals, before trying again.
- Also in: fhandler/socket_local.cc
- Run: `./run fhandler-socket_inet/async.c`
- Printed:

		BUG: nonblocking recv() doesn't return within 5 s, expected EAGAIN; SIGKILL doesn't end it

## accept() in a child loops forever if the parent calls shutdown() on the listening socket

- Line 1170, medium, ran on Windows.
- Problem: shutdown() records FD_CLOSE for all processes that share the socket, but saw_shutdown_read() only in its own fhandler. In the child, wait_for_events() therefore returns at once without an error, accept() says WSAEWOULDBLOCK, and accept4() tries again forever. This uses a whole CPU, and not even SIGKILL ends the child.
- Example: A child waits in accept() on a socket of its parent, and the parent calls shutdown(fd, SHUT_RDWR) to stop it. Actual: accept() never returns. Expected: EINVAL.
- Fix: Keep the information that the socket was shut down in wsa_event, which all processes and duplicates share, or let accept4() fail with EINVAL if FD_CLOSE is set for a listening socket.
- Also in: fhandler/socket_local.cc
- Run: `./run fhandler-socket_inet/shutlisten.c`
- Printed:

		BUG: accept() in the child doesn't return within 5 s, expected EINVAL; SIGKILL doesn't end it

## send() on a TCP socket never returns after SO_SNDBUF was set to 0

- Line 1766, medium, ran on Windows.
- Problem: send_internal() splits data into pieces of at most wmem() bytes, which is the value of SO_SNDBUF. Windows accepts 0, so each piece has 0 bytes, and the loop never gets any further. It uses a whole CPU, and not even SIGKILL ends it.
- Example: setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &zero, 4), then send(fd, "x", 1, 0). Actual: never returns. Expected: 1 (Linux uses a minimum size instead of 0).
- Fix: In setsockopt(), set wmem() to at least some minimum, such as Linux's 4608, if SO_SNDBUF is set to less.
- Run: `./run fhandler-socket_inet/sndbuf0.c`
- Printed:

		BUG: send() of 1 byte doesn't return within 5 s after SO_SNDBUF = 0, expected 1; SIGKILL doesn't end it

## accept() ignores SO_RCVTIMEO, and connect() ignores SO_SNDTIMEO

- Line 645, medium, ran on Windows.
- Problem: wait_for_events() only uses the timeouts for FD_READ and FD_WRITE, and waits without a limit for FD_ACCEPT and FD_CONNECT. On Linux, SO_RCVTIMEO also limits accept(), and SO_SNDTIMEO connect() (socket(7)). Programs that rely on that hang.
- Example: SO_RCVTIMEO of 1 s on a listening socket, then accept() without a client. Actual: it waits forever. Expected: EAGAIN after 1 s. Likewise connect() to an address that doesn't answer, where EINPROGRESS is expected after SO_SNDTIMEO.
- Fix: Use rcvtimeo() for FD_ACCEPT and sndtimeo() for FD_CONNECT, too. Let connect() return EINPROGRESS after the timeout, without setting connect_failed.
- Run: `./run fhandler-socket_inet/timeouts.c`
- Printed:

		BUG: accept() = -1, Interrupted system call; expected EAGAIN after 1 s, not SIGALRM after 5 s

## read() of 0 bytes on a socket waits for data, and removes a datagram

- Line 1662, medium, ran on Windows.
- Problem: read() with a length of 0 calls recv_internal() like any other read. So it waits until something arrives, and takes a whole datagram away from a UDP socket. POSIX and Linux return 0 at once without any other effect, and readv() already does.
- Example: read(fd, buf, 0) on a connected TCP socket with nothing to read. Actual: it blocks. Expected: 0 at once. On a UDP socket with one datagram, a recv() after it finds nothing. Expected: the datagram.
- Fix: Return at the start of fhandler_socket_wsock::read() if len is 0. recv() has to keep its behaviour.
- Run: `./run fhandler-socket_inet/read0.c`
- Printed:

		BUG: read() of 0 bytes = -1, Interrupted system call; expected 0 at once

## connect(), sendto() and sendmsg() overflow the stack if the address length is larger than 128

- Line 144, medium, ran on Windows.
- Problem: get_inet_addr_inet() copies as many bytes as the caller says into a struct sockaddr_storage on the stack, without checking the length. A larger length overwrites the stack, including return addresses. A too small length, e.g. 0 in a msghdr with a msg_name, isn't checked either.
- Example: connect(s, addr, 1024) or sendto(..., addr, 1024) with a valid sockaddr_in at the start of a larger buffer. Actual: the process crashes with SIGSEGV. Expected: EINVAL.
- Fix: At the start of get_inet_addr_inet(), fail with EINVAL if inlen is larger than sizeof (struct sockaddr_storage), or smaller than the address structure of the family.
- Run: `./run fhandler-socket_inet/addrlen.c`
- Printed:

		BUG: connect() with an address of 1024 bytes: killed by signal 11, expected EINVAL

## recvfrom() on an unconnected UDP socket fails with ENETRESET after an ICMP "TTL exceeded" message

- Line 966, medium, ran on Windows.
- Problem: set_socket_handle() switches off WSAECONNRESET for UDP sockets, but not its sibling WSAENETRESET (SIO_UDP_NETRESET). So if a router reports that one sent datagram ran out of hops, a later recvfrom() fails, although this has nothing to do with the other peers. On Linux, an unconnected socket doesn't get such errors, and a server may end because of it.
- Example: A UDP server sends to some address, and a router on the way answers with ICMP type 11. Actual: the next recvfrom() = -1 with ENETRESET. Expected: it goes on waiting. The program makes the ICMP message itself, with a raw socket, so it needs ADMIN=1.
- Fix: Also call WSAIoctl() with SIO_UDP_NETRESET, i.e. `_WSAIOW` (IOC_VENDOR, 15), and FALSE. (Tried.)
- Run: `ADMIN=1 ./run fhandler-socket_inet/netreset.c`
- Printed:

		BUG: recvfrom() = -1, Network dropped connection on reset; expected a timeout (EAGAIN)

## With SO_OOBINLINE, poll() and a waiting recv() don't notice an urgent byte

- Line 1390, medium, ran on Windows.
- Problem: Inline urgent data is emulated: recv_internal() looks once at the start whether an urgent byte is there, and otherwise only waits for FD_READ, which Winsock doesn't signal for urgent data. poll(POLLIN) and select() don't look for FD_OOB either. If an urgent byte is followed by normal data, MSG_WAITALL waits for more urgent data forever.
- Example: SO_OOBINLINE is set, a program waits in recv() or poll(POLLIN), and the peer calls send(fd, "!", 1, MSG_OOB). Actual: recv() goes on waiting, and poll() returns 0. Expected: 1 at once.
- Fix: If oobinline is set, wait for FD_READ | FD_OOB, and look with SIOCATMARK before each WSARecv() in the loop which of them to read. Let peek_socket() in select.cc also look at FD_OOB for reading then.
- Run: `./run fhandler-socket_inet/oobinline.c`
- Printed:

		BUG: poll(POLLIN) = 0, expected 1

## An IPv6 server socket doesn't get IPv4 clients, because IPV6_V6ONLY is on by default

- Line 939, medium, ran on Windows.
- Problem: Windows sets IPV6_V6ONLY for new IPv6 sockets, and Cygwin leaves it so. RFC 3493, POSIX and Linux have it off by default. So servers that only listen on "::" and expect IPv4 clients there don't get any, and connect() to ::ffff:a.b.c.d fails with EADDRNOTAVAIL.
- Example: socket(AF_INET6), bind() to ::, listen(), then a client connects to 127.0.0.1 at that port. Actual: ECONNREFUSED. Expected: success. I found nothing in the documentation or the source that says that this is on purpose.
- Fix: Set IPV6_V6ONLY to 0 in fhandler_socket_inet::socket() if af is AF_INET6. This is a visible change: a server that binds both :: and 0.0.0.0 without setting the option would then get EADDRINUSE, as on Linux.
- Run: `./run fhandler-socket_inet/v6only.c`
- Printed:

		BUG: IPV6_V6ONLY is 1, and connect() to 127.0.0.1 = -1, Connection refused; expected 0 and 0

## connect() with AF_UNSPEC and sizeof (struct sockaddr) doesn't disconnect an IPv6 UDP socket

- Line 1064, medium, ran on Windows.
- Problem: To dissolve the association, connect() builds an address of zeros with the family of the socket, but passes the length of the program's address to Winsock. A struct sockaddr has 16 bytes, which is too short for IPv6. So the call fails, and the socket stays connected to its old peer.
- Example: A connected AF_INET6 datagram socket, then struct sockaddr sa = {AF_UNSPEC}; connect(s, &sa, sizeof sa). Actual: EFAULT, and getpeername() still returns the peer. Expected: 0, then ENOTCONN. For IPv4, a length of 2, which Linux accepts, also fails.
- Fix: If reset is true, set namelen to the size of sockaddr_in or sockaddr_in6, depending on the family of the socket.
- Run: `./run fhandler-socket_inet/v6disconnect.c`
- Printed:

		BUG: connect(AF_UNSPEC) = -1, Bad address; then getpeername() = 0; expected 0 and -1

## accept() drops the client's connection if the descriptor table is full

- Line 1179, medium, ran on Windows.
- Problem: accept4() first takes the connection from the queue, and only then looks for a free descriptor. If there is none, it closes the connection and fails with EMFILE. Linux reserves the descriptor first, so the connection stays in the queue for a later accept().
- Example: Use up all descriptors, call accept() (EMFILE), close one descriptor, and call accept() again. Actual: EAGAIN, and the client has lost its connection. Expected: the connection.
- Fix: Check for a free descriptor before calling ::accept(), and fail with EMFILE without taking the connection. Another thread can still take the last one afterwards, but that is rare.
- Also in: fhandler/socket_local.cc
- Run: `./run fhandler-socket_inet/acceptfull.c`
- Printed:

		BUG: accept() = -1 (Resource temporarily unavailable) after closing a descriptor, expected the connection; the client's recv() = 0 ()

## A blocking write() of 4 GiB or more to a socket returns the size modulo 4 GiB

- Line 1811, medium, ran on Windows.
- Problem: send_internal() adds up the bytes of all pieces in a DWORD. If a blocking call sends 4 GiB or more, the sum overflows, and the program is told a much smaller number, or 0. It then sends the rest again, so the peer gets wrong data.
- Example: writev() of 1024 buffers of 4 MiB on a blocking TCP socket. Actual: it returns 0, but the peer got 4294967296 bytes. Expected: what was sent (Linux sends at most 2147479552 bytes per call). write(fd, p, 5 GiB) goes through the same sum and should return 1 GiB.
- Fix: Make "sum" an ssize_t, and also "ret" in recv_internal(), which has the same problem with MSG_WAITALL. Or limit each call to 0x7ffff000 bytes, as Linux does.
- Also in: fhandler/socket_local.cc
- Run: `T=120 ./run fhandler-socket_inet/big.c`
- Printed:

		BUG: writev() of 4294967296 bytes returned 0, but the peer got 4294967296

## After a child has bound or connected a socket, getsockname() returns port 0 and listen() fails in the parent

- Line 1229, medium, ran on Windows.
- Problem: Winsock remembers in each process whether a socket is bound, so the parent doesn't know what its child has done. getsockname() gets WSAEINVAL and returns 0.0.0.0:0 as if the socket were unbound. listen() gets the same error, tries to bind the socket itself, and fails with EINVAL.
- Example: socket(), fork(), bind() in the child, then getsockname() and listen() in the parent. Actual: port 0, and EINVAL. Expected: the port, and 0. getsockname() after a connect() in a child also returns port 0.
- Fix: After WSAEINVAL, try again with a new handle from DuplicateHandle(), which asks the kernel, as new_handle_if_connected() does for getpeername(). A new dup() in the parent gave the right port, and listen() worked with it.
- Run: `./run fhandler-socket_inet/childbind.c`
- Printed:

		BUG: getsockname() = 0, port 0; listen() = -1, Invalid argument; expected 0, a port, 0

## recv() on a connected UDP socket never fails with ECONNREFUSED if nobody listens on the port

- Line 966, medium, ran on Windows.
- Problem: set_socket_handle() switches off the errors that come from ICMP "port unreachable" messages, so that sendto() to one dead peer doesn't disturb an unconnected socket. But connect() doesn't switch them on again. So clients of a service that isn't running, e.g. a DNS server, wait for their timeout, or forever.
- Example: connect() a UDP socket to a port of 127.0.0.1 without a listener, send(), recv(). Actual: recv() waits until SO_RCVTIMEO is over. Expected: ECONNREFUSED at once. The comment there only speaks about sendto(), so this doesn't look intended.
- Fix: Set SIO_UDP_CONNRESET to TRUE after a successful connect() of a datagram socket, and to FALSE after connect() with AF_UNSPEC. Turn WSAECONNRESET into ECONNREFUSED for datagram sockets (with a changed DLL, recv() failed at once with ECONNRESET).
- Run: `./run fhandler-socket_inet/udprefused.c`
- Printed:

		BUG: recv() = -1, Resource temporarily unavailable; expected ECONNREFUSED, not a timeout

## readv() and writev() on a socket cut buffer lengths of 4 GiB or more to 32 bits

- Line 1691, low, ran on Windows.
- Problem: read() and write() split buffers that don't fit into the 32-bit length of a WSABUF, but readv(), writev(), recvmsg() and sendmsg() just assign iov_len. A buffer of exactly 4 GiB gets the length 0, so readv() returns 0, which means the end of the data. If more buffers follow a cut one, writev() skips data without an error.
- Example: readv() with one buffer of 4 GiB while 5 bytes are there. Actual: 0. Expected: 5. writev() of it also returns 0.
- Fix: For streams, limit the total to 0x7ffff000 bytes as Linux does: shorten the buffer that reaches the limit, and leave out those after it. Datagrams to send should fail with EMSGSIZE.
- Also in: fhandler/socket_local.cc
- Run: `./run fhandler-socket_inet/iov4g.c`
- Printed:

		BUG: readv() = 0, expected 5 (0 means EOF)

## getsockopt(IPV6_V6ONLY) on a UDP or raw socket only sets one byte of the int

- Line 2616, low, ran on Windows.
- Problem: For these sockets, Windows returns IPV6_V6ONLY as one byte with a length of 1. getsockopt() widens such results to an int for some options, such as SO_KEEPALIVE, but not for this one. The other three bytes of the program's variable keep what was there, so the option may look set although it is off.
- Example: int v = 0x55555555; getsockopt(udp6, IPPROTO_IPV6, IPV6_V6ONLY, &v, &len) after setting the option to 0. Actual: 0x55555500 and length 1. Expected: 0 and 4.
- Fix: Set onebyte for IPPROTO_IPV6 and IPV6_V6ONLY if Winsock returned a length of 1.
- Run: `./run fhandler-socket_inet/v6onlyopt.c`
- Printed:

		BUG: IPV6_V6ONLY is 0x55555500 with a length of 1, expected 0 and 4

## sendmsg() with msg_iovlen 0 on a UDP socket returns 0, but sends nothing

- Line 1738, low, ran on Windows.
- Problem: The loop in send_internal() runs once per buffer. With no buffers at all, it never calls WSASendMsg() or WSASendTo(), and returns 0 as if it had worked. Linux sends an empty datagram.
- Example: struct msghdr m = {.msg_name = &a, .msg_namelen = sizeof a}; sendmsg(s, &m, 0). Actual: 0, and nothing arrives. Expected: 0, and the receiver gets a datagram of 0 bytes.
- Fix: In sendmsg(), use one empty WSABUF if msg_iovlen is 0 and the socket isn't a stream.
- Also in: fhandler/socket_local.cc
- Run: `./run fhandler-socket_inet/iovlen0.c`
- Printed:

		BUG: sendmsg() = 0, recv() = -1, Resource temporarily unavailable; expected 0 and 0

## bind() of a used UDP port fails with EACCES, and a failed bind() makes SO_REUSEADDR impossible

- Line 1037, low, ran on Windows.
- Problem: If only the second UDP socket has SO_REUSEADDR, Windows refuses bind() with WSAEACCES, which becomes EACCES. Programs that look for EADDRINUSE to try another port then give up. Also, bind() sets SO_EXCLUSIVEADDRUSE, which stays set if it fails, and then Windows refuses SO_REUSEADDR for this socket.
- Example: bind() with SO_REUSEADDR to a UDP port that another socket uses without it. Actual: EACCES. Expected: EADDRINUSE. Or: a failed bind(), then setsockopt(SO_REUSEADDR) on the same UDP socket. Actual: EINVAL. Expected: 0.
- Fix: In bind(), turn WSAEACCES into EADDRINUSE for datagram sockets with SO_REUSEADDR, and set SO_EXCLUSIVEADDRUSE back to 0 if ::bind() fails.
- Run: `./run fhandler-socket_inet/udpreuse.c`
- Printed:

		BUG: bind() with SO_REUSEADDR = -1, Permission denied; expected EADDRINUSE

## recvfrom() and recvmsg() on a TCP socket return an address length of 16 without an address

- Line 1598, low, ran on Windows.
- Problem: For stream sockets, recv_internal() doesn't write an address, but leaves the length as the program has set it. Linux sets it to 0. So the program sees garbage as the address, and a sendto() with it fails. For the same reason, recvmsg() returns the flags that were passed in, such as MSG_PEEK, in msg_flags.
- Example: recvfrom(tcp, buf, 10, 0, &from, &len), then sendto(tcp, buf, n, 0, &from, len). Actual: len is 16, and sendto() fails with EAFNOSUPPORT. Expected: len is 0, and sendto() returns 5.
- Fix: For SOCK_STREAM, set namelen and dwFlags of the WSAMSG to 0 before returning from recv_internal(). Ignore the address in sendto() and sendmsg() on stream sockets, as Linux does.
- Run: `./run fhandler-socket_inet/tcpname.c`
- Printed:

		BUG: recvfrom() sets the length to 16, and the family is 0x5555, expected 0

## After the peer has reset a TCP connection, write() never raises SIGPIPE

- Line 1837, low, ran on Windows.
- Problem: After a reset, each send() and write() fails with ECONNRESET. On Linux, only the first one does, and then they fail with EPIPE and raise SIGPIPE, as POSIX wants for a socket that is no longer connected. So a program that ignores write errors runs on forever, instead of being ended by SIGPIPE.
- Example: The peer closes the connection with unread data, and the program calls write() 20 times. Actual: ECONNRESET each time. Expected: SIGPIPE.
- Fix: Remember that a call has already failed with ECONNRESET on this stream socket, and from then on treat the error like ECONNABORTED and ESHUTDOWN: EPIPE and SIGPIPE.
- Run: `./run fhandler-socket_inet/sigpipe.c`
- Printed:

		BUG: the child wasn't ended by a signal, expected SIGPIPE

## Sockets from accept() don't inherit SO_RCVTIMEO, SO_SNDTIMEO and SO_OOBINLINE

- Line 1183, low, ran on Windows.
- Problem: Cygwin implements these three options itself and keeps them in the fhandler. accept4() makes a new fhandler with the default values. On Linux, the new socket inherits them, like the options that Winsock implements, e.g. TCP_NODELAY and SO_KEEPALIVE.
- Example: SO_RCVTIMEO of 1 s on the listening socket, accept(), then getsockopt(SO_RCVTIMEO) on the new socket. Actual: 0, so its recv() waits forever. Expected: 1 s.
- Fix: Copy rcvtimeo(), sndtimeo() and oobinline to the new fhandler in accept4().
- Also in: fhandler/socket_local.cc
- Run: `./run fhandler-socket_inet/inherit.c`
- Printed:

		BUG: SO_RCVTIMEO is 0 s, SO_OOBINLINE is 0, expected 1 and 1

## getsockopt() writes 4 bytes into a buffer of 1 byte for several options

- Line 2484, low, ran on Windows.
- Problem: SO_TYPE, SO_OOBINLINE and TCP_QUICKACK, and the options that are widened from one byte (SO_KEEPALIVE, SO_DONTROUTE, TCP_NODELAY, TCP_FASTOPEN), write an int without looking at `*optlen`. So they overwrite up to 3 bytes behind a smaller buffer. Linux writes only as much as fits. SO_OOBINLINE also doesn't set `*optlen`.
- Example: char v; socklen_t len = 1; getsockopt(s, SOL_SOCKET, SO_TYPE, &v, &len). Actual: 4 bytes are written, and len is 4. Expected: 1 byte, and len is 1.
- Fix: Return all these values through one helper that copies MIN (`*optlen`, sizeof (int)) bytes and sets `*optlen` to that.
- Also in: fhandler/socket_local.cc
- Run: `./run fhandler-socket_inet/optlen.c`
- Printed:

		BUG: SO_TYPE = 0, length 4, the bytes behind the buffer are 00 00 00, expected aa aa aa

## ioctl(FIONREAD) on a UDP socket returns the size of all waiting datagrams together

- Line 2707, low, ran on Windows.
- Problem: Winsock's FIONREAD counts all datagrams in the queue. On Linux, it is the size of the next one (udp(7)). Programs that use it to learn the size of the next datagram get a wrong number.
- Example: Datagrams of 5 and 12 bytes are waiting, then ioctl(fd, FIONREAD, &n). Actual: 17. Expected: 5.
- Fix: For datagram sockets, if the result isn't 0, get the size of the first datagram with WSARecv() and MSG_PEEK into a buffer of 64 KiB.
- Run: `./run fhandler-socket_inet/fionread.c`
- Printed:

		BUG: FIONREAD = 17, expected 5

## send() on a UDP socket without a peer fails with ENOTCONN instead of EDESTADDRREQ

- Line 1783, low, ran on Windows.
- Problem: Winsock returns WSAENOTCONN if a datagram socket isn't connected and no address is given, and send_internal() passes that on. POSIX and Linux use EDESTADDRREQ for sockets that aren't connection-mode.
- Example: send(udp, "x", 1, 0) on a new UDP socket. Actual: ENOTCONN. Expected: EDESTADDRREQ.
- Fix: In send_internal(), change WSAENOTCONN to WSAEDESTADDRREQ for sockets other than SOCK_STREAM if no address was given.
- Run: `./run fhandler-socket_inet/destaddr.c`
- Printed:

		BUG: send() = -1, Transport endpoint is not connected; expected EDESTADDRREQ

## sockatmark() and ioctl(SIOCATMARK) fail without setting errno

- Line 2729, low, ran on Windows.
- Problem: For SIOCATMARK, ioctl() returns the result of Winsock's ioctlsocket() without calling set_winsock_errno() after an error, unlike for FIONREAD. So errno keeps its old value, maybe 0. The same is true if WSAAsyncSelect() fails for FIOASYNC.
- Example: errno = 0; sockatmark(fd) on a UDP socket. Actual: -1 with errno 0. Expected: -1 with an error such as ENOTTY, as on Linux.
- Fix: Call set_winsock_errno() if ioctlsocket() or WSAAsyncSelect() returns SOCKET_ERROR.
- Run: `./run fhandler-socket_inet/atmark.c`
- Printed:

		BUG: sockatmark() = -1, errno 0

## What else was checked

I read all of socket_inet.cc with its callers in net.cc, poll.cc and select.cc, and compared about 200 calls with Linux; all bugs are upstream's, none comes from this fork's changes. A DLL with trial fixes confirmed the cause of nine of them: events copied by accept(), send() after a half-close, both UDP_SEGMENT bugs, the control buffer that is too small, msg_controllen 0, MSG_WAITALL, ENETRESET and ECONNREFUSED. Suspicions that turned out wrong: lengths or addresses clobbered when several threads receive, poll() on raw sockets, one-byte multicast options, TCP_FASTOPEN values, and data that arrives before accept(). Left out as documented, on purpose or a missing feature: shutdown() succeeding on an unconnected socket, IP_TOS, the position of the urgent mark, and MSG_TRUNC as a flag for recv(), which is silently ignored.
