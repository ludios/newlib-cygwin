# Bugs found in winsup/cygwin/fhandler/socket_local.cc

[README.md](../README.md) explains this.

## socketpair() can give one end of the pair to another process

- Line 368, high, ran on Windows.
- Problem: For a moment, socketpair() listens on a TCP port of 127.0.0.1, and takes the first connection that arrives without checking that it comes from its own second socket. Windows hands out ports one after another, so any process, also one of another user, can guess the port and connect first. It then reads what the program writes to sv[0] and can send data to it, while sv[1] is connected to nobody.
- Example: One process calls socketpair (AF_UNIX, SOCK_STREAM, 0, sv) while another keeps calling connect() to the next port. Actual: the other process receives what is written to sv[0], here in the 2nd call of socketpair(). Expected: only sv[1] gets it.
- Fix: After ::accept(), compare the address of the peer with ::getsockname() of outsock. If they differ, close that connection and accept the next one. (Tried with a changed DLL: 40 of 40 calls were right.)
- Run: `T=60 ./run fhandler-socket_local/stolen.c`
- Printed:

		attacker: received "secret" / BUG: 2 socketpair() calls, 0 failed, another process has got one end: yes, expected no

## connect() and sendto() need only read permission for the socket's file, not write permission

- Line 121, high, ran on Windows.
- Problem: get_inet_addr_local() opens the socket's file with GENERIC_READ only. Linux requires write permission. With the usual umask of 022, bind() creates the file with mode 0644, so other users can connect to sockets that are closed to them on Linux.
- Example: chmod ("sock", 0444), then connect() to it as a user without administrator's rights. Actual: 0. Expected: -1 with EACCES.
- Fix: Ask for GENERIC_READ | FILE_WRITE_DATA | SYNCHRONIZE in NtOpenFile(). (Tried with a changed DLL: connect() then fails with EACCES.)
- Run: `./run fhandler-socket_local/permission.c`
- Printed:

		BUG: mode 444, access(W_OK) = -1, connect() = 0 (success), expected -1 (Permission denied)

## SO_PEERCRED and getpeereid() believe whatever pid, uid and gid the client sends

- Line 513, high, ran on Windows.
- Problem: In the handshake, the client sends its own credentials over TCP, and accept() stores them unchecked. A client that does the handshake itself, with the secret from the socket's file, can claim to be any user. Servers that rely on getpeereid() or SO_PEERCRED to find out who the client is, such as PostgreSQL with "peer" authentication, let it in.
- Example: A client with uid 197608 reads port and secret from the socket's file, connects with TCP, and sends the secret and { pid 4242, uid 18, gid 544 }. Actual: the server's getsockopt (SO_PEERCRED) returns these numbers. Expected: the client's real ones.
- Fix: In af_local_accept(), find the process that owns the client's port with GetExtendedTcpTable(), and take uid and gid from its token, or at least refuse the client if they differ from what it has sent. This isn't a tiny change.
- Run: `./run fhandler-socket_local/cred.c`
- Printed:

		BUG: client is pid 2033, uid 197608, but SO_PEERCRED says pid 4242, uid 18, gid 544, getpeereid() says uid 18, gid 544

## close() with unread data destroys the answer that the peer hasn't read yet

- Line 725, high, ran on Windows.
- Problem: If a socket still contains unread data, closesocket() resets the TCP connection, and Windows then throws away what the peer has received but not read. On Linux, the peer of a Unix domain socket can still read everything that was sent before close(). So a server that answers without having read the whole request, e.g. with an error message, loses its answer.
- Example: The client writes 20000 bytes, the server reads 100 of them, writes "error" and ends, then the client calls read(). Actual: -1 with ECONNABORTED, 50 of 50 times. Expected: 5 bytes.
- Fix: In close() of a connected stream socket, if NtQueryObject() says that this is the last handle (HandleCount 1), call shutdown (SD_SEND), and read and discard what has already arrived, without waiting for more, before closing. (Tried with a changed DLL: 50 of 50 answers arrived.)
- Run: `./run fhandler-socket_local/answer.c`
- Printed:

		BUG: the client has got the answer 0 of 50 times, otherwise read() failed with "Software caused connection abort", expected always

## Datagrams get lost without an error if the receiver is slower than the sender

- Line 1453, high, ran on Windows.
- Problem: Datagram sockets are UDP sockets, and Windows drops datagrams as soon as the receive buffer of 64 KB is full. write() and send() still report success. On Linux, Unix domain datagrams never get lost: the sender waits, or gets EAGAIN.
- Example: socketpair (AF_UNIX, SOCK_DGRAM, 0, p); a child writes 2000 datagrams of 1000 bytes, and the parent needs 0.1 ms for each. Actual: all write() calls succeed, and 111 datagrams arrive. Expected: 2000 arrive.
- Fix: Setting SO_RCVBUF to some MB in socket() and socketpair() makes it much rarer: with 8 MB, all 2000 arrived. Making it impossible needs something other than UDP.
- Run: `./run fhandler-socket_local/datagrams.c`
- Printed:

		BUG: 2000 write() calls succeeded, but only 111 datagrams arrived

## accept() copies the server's pending events: poll() lies, and the end of data gets lost

- Line 1170, high, ran on Windows. The list has it at winsup/cygwin/fhandler/socket_inet.cc:1190, because [that file](../fhandler-socket_inet/bugs.md) has the same bug.
- Problem: accept4() sets the events of the new socket to those of the listening one. If another process or thread has just seen the next client with poll(), FD_ACCEPT gets copied and is never cleared, so poll() reports POLLIN for the new socket for ever: event loops spin, and a blocking read() waits. The assignment also overwrites an FD_CLOSE that the handshake has recorded, so read() then never returns 0.
- Example: 4 processes call poll() and accept4() for one listening socket, with 4 busy clients. Actual: for 52 of 400 accepted sockets, poll() returns POLLIN although read() fails with EAGAIN. Expected: 0. For FD_CLOSE, see fdclose.c in the same directory: a nonblocking client calls connect() and shutdown (SHUT_WR) before accept(), and the server never sees the end.
- Fix: Replace the line by: sock->wsock_events->events |= FD_WRITE; (Tried with a changed DLL: both symptoms are gone.)
- Also in: fhandler/socket_inet.cc
- Run: `T=60 ./run fhandler-socket_local/pollin.c`
- Printed:

		BUG: for 52 of 400 accepted sockets, poll() says POLLIN although read() fails with EAGAIN (0 other)

## A signal during accept() makes it fail with ECONNABORTED, and the client is refused

- Line 455, medium, ran on Windows.
- Problem: After Winsock's accept(), the server waits for the client's secret and credentials. If a signal handler without SA_RESTART runs then, recvfrom() fails with EINTR, which accept() takes for a wrong client: it closes the connection. A server that gets SIGCHLD or SIGALRM loses clients now and then, especially if the machine is busy.
- Example: A server with a timer of 20 ms and a handler without SA_RESTART calls accept() in a loop, and the clients get little CPU time. Actual: after 25 to 160 connections, accept() fails with ECONNABORTED and the client's connect() with ECONNREFUSED. Expected: no client is lost.
- Fix: In the four loops of af_local_recv_secret() etc., go on if recvfrom() or sendto() fails with EINTR, because the handler has already run. (Tried with a changed DLL: none of 2500 and 1208 connections were lost.)
- Run: `T=30 ./run fhandler-socket_local/eintr.c`
- Printed:

		BUG: 590 signals, 128 connections accepted, 1 lost, expected none

## Nonblocking read() and accept() never return with FIOASYNC, and SIGKILL doesn't help

- Line 1122, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/socket_inet.cc:626, because [that file](../fhandler-socket_inet/bugs.md) has the same bug.
- Problem: With FIOASYNC, wait_for_events() returns 0 at once, also if nothing is there. The loops in accept4() and recv_internal() then get WSAEWOULDBLOCK and try again for ever, with 100% CPU. The thread never leaves the DLL, so not even SIGKILL ended the process within 5 s.
- Example: ioctl (fd, FIOASYNC, &on) on a nonblocking socket, then read() or accept() when nothing is there. That is what a SIGIO handler does, which reads until EAGAIN. Actual: an endless loop. Expected: -1 with EAGAIN.
- Fix: In both loops, stop at WSAEWOULDBLOCK if async_io () is set and the call is nonblocking (tried with a changed DLL, works). A blocking call should wait there with cygwait(), so that signals work.
- Also in: fhandler/socket_inet.cc
- Run: `T=45 ./run fhandler-socket_local/async.c`
- Printed:

		(SIGKILL doesn't end it within 5 s, either) / BUG: nonblocking accept() with FIOASYNC: loops for ever, expected EAGAIN

## After setsockopt (SO_SNDBUF) with 0, write() loops for ever, and SIGKILL doesn't help

- Line 1638, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/socket_inet.cc:1766, because [that file](../fhandler-socket_inet/bugs.md) has the same bug.
- Problem: setsockopt() stores the 0 with wmem (), and send_internal() sends pieces of at most wmem () bytes. So it sends 0 bytes again and again, and never gets further. Not even SIGKILL ended the process within 5 s. Linux raises small values to a minimum of 4608.
- Example: int zero = 0; setsockopt (fd, SOL_SOCKET, SO_SNDBUF, &zero, sizeof zero); write (fd, "x", 1). Actual: an endless loop. Expected: 1.
- Fix: Before calling Winsock, raise smaller values of SO_SNDBUF to 4608, as Linux does. (Tried.)
- Also in: fhandler/socket_inet.cc
- Run: `./run fhandler-socket_local/sndbuf.c`
- Printed:

		(SIGKILL doesn't end it within 5 s, either) / BUG: write() loops for ever, expected 1

## connect() fails with ECONNREFUSED after 2 s if the server's backlog is full

- Line 1067, medium, ran on Windows.
- Problem: listen() passes the program's backlog to Windows, which refuses TCP connections when it is full, and connect() gives up after 2 s. On Linux, a blocking connect() of a Unix domain socket waits until there is space. So clients fail if a server with a small backlog is busy for more than 2 s.
- Example: listen (fd, 5), then 20 clients call connect() while the server does something else for 4 s. Actual: 15 clients get ECONNREFUSED. Expected: all can connect.
- Fix: Always call ::listen (get_socket (), SOMAXCONN), because connect() waits for accept() anyway. (Tried with a changed DLL: 20 of 20 clients could connect.)
- Run: `T=60 ./run fhandler-socket_local/backlog.c`
- Printed:

		BUG: listen (5), 5 of 20 clients could connect, expected all

## accept() ignores SO_RCVTIMEO and waits for ever

- Line 1122, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/socket_inet.cc:645, because [that file](../fhandler-socket_inet/bugs.md) has the same bug.
- Problem: wait_for_events() in socket_inet.cc only uses the receive timeout when it waits for FD_READ, not for FD_ACCEPT. On Linux, SO_RCVTIMEO also limits accept(), and socket(7) says so. A server that uses it to do something else regularly hangs.
- Example: Set SO_RCVTIMEO of a listening socket to 300 ms, then call accept() without a client. Actual: it still waits after 3 s. Expected: -1 with EAGAIN after 300 ms.
- Fix: In wait_for_events() in socket_inet.cc, use rcvtimeo () for event_mask & (FD_READ | FD_ACCEPT). (Tried.)
- Also in: fhandler/socket_inet.cc
- Run: `./run fhandler-socket_local/timeout.c`
- Printed:

		BUG: accept() with SO_RCVTIMEO of 300 ms still waits after 3 s, expected EAGAIN after 300 ms

## If accept() fails with EMFILE, the waiting client is disconnected

- Line 1160, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/socket_inet.cc:1179, because [that file](../fhandler-socket_inet/bugs.md) has the same bug.
- Problem: accept4() takes the connection and does the handshake before it looks for a free descriptor. If there is none, it closes the connection. On Linux, the client stays in the queue until the server has closed something. (prime/tests/unix.c, no_descriptors, knows about this difference.)
- Example: Fill the descriptor table, call accept() while a client waits, close two descriptors, call accept() again. Actual: the client has connected, reads 0 bytes, and the second accept() finds nobody. Expected: the second accept() returns this client.
- Fix: Before ::accept (), check whether the descriptor table has a free entry, and fail with EMFILE if not.
- Also in: fhandler/socket_inet.cc
- Run: `./run fhandler-socket_local/emfile.c`
- Printed:

		BUG: accept(): -1 (Too many open files); after closing some files, accept() doesn't return the client, which was disconnected

## Any process can send to a datagram socket, whatever the permissions of its file are

- Line 1329, medium, ran on Windows.
- Problem: A datagram socket is a UDP socket on 127.0.0.1 that accepts datagrams from everybody. Stream sockets have a secret, but datagram sockets don't check anything. The port isn't secret either, as Windows lists all UDP ports and their processes.
- Example: chmod ("sock", 0), so that sendto() its name fails with EACCES, then send a UDP datagram to the port that GetExtendedUdpTable() reports for the server. Actual: the server receives "forged". Expected: nothing.
- Fix: There is no small one: each datagram would have to begin with the secret from the socket's file, which recv_internal() checks and removes. That doesn't work together with older DLLs.
- Run: `CC_ARGS=-liphlpapi ./run fhandler-socket_local/udp.c`
- Printed:

		BUG: then the server received "forged" from a process that can't read the file, expected nothing

## getsockopt() writes 4 bytes even if the buffer is shorter

- Line 1722, medium, ran on Windows. The list has it at winsup/cygwin/fhandler/socket_inet.cc:2484, because [that file](../fhandler-socket_inet/bugs.md) has the same bug.
- Problem: For SO_TYPE, SO_LINGER and all options that getsockopt() doesn't know, such as SO_KEEPALIVE, it ignores `*optlen`. It writes 4 bytes and sets `*optlen` to 4. If the buffer is shorter, that overwrites what follows it, while Linux only writes `*optlen` bytes.
- Example: socklen_t len = 1; getsockopt (fd, SOL_SOCKET, SO_TYPE, buf, &len). Actual: 4 bytes of buf are written and len is 4. Expected: 1 byte, and len is 1.
- Fix: Put the value into a local variable, copy MIN (`*optlen`, sizeof value) bytes of it, and set `*optlen` to that.
- Also in: fhandler/socket_inet.cc
- Run: `./run fhandler-socket_local/getsockopt.c`
- Printed:

		BUG: getsockopt (SO_TYPE) with a length of 1: 0, length is now 4, 3 bytes behind the buffer changed, expected 0

## recvmsg() never reports MSG_TRUNC for a datagram that it has cut off

- Line 1363, medium, ran on Windows.
- Problem: If a datagram doesn't fit, recv_internal() returns the part that fits, but doesn't tell recvmsg() that the rest is lost. msg_flags just contains the flags that the program has passed, such as MSG_PEEK. So a program can't notice that the message isn't complete.
- Example: Send a datagram of 10 bytes, and call recvmsg() with a buffer of 4. Actual: 4, and msg_flags is 0. Expected: 4, and msg_flags contains MSG_TRUNC.
- Fix: At the end of recv_internal(), set wsamsg->dwFlags to MSG_TRUNC if the error was WSAEMSGSIZE, and to 0 otherwise. (Tried.)
- Run: `./run fhandler-socket_local/trunc.c`
- Printed:

		BUG: recvmsg() of 4 bytes of a datagram of 10: 4, msg_flags 0x0, expected MSG_TRUNC (0x100)

## connect() and sendto() to a datagram socket succeed although its server has ended

- Line 1434, medium, ran on Windows.
- Problem: For datagram sockets, nothing checks whether anybody still uses the port in the socket's file. So everything that is sent gets lost without an error, or even goes to another program that has the port now. Linux fails with ECONNREFUSED.
- Example: Bind a datagram socket to "dg", close it, then connect() or sendto() "dg" from another one. Actual: 0 and 1. Expected: -1 with ECONNREFUSED.
- Fix: For a file of type 'd', look for the port in GetUdpTable(), as connect_syslogd() in syslog.cc already does, at least in connect(), and fail with ECONNREFUSED if it is missing.
- Run: `./run fhandler-socket_local/stale.c`
- Printed:

		BUG: connect(): 0 (success), expected -1 (Connection refused) / BUG: sendto(): 1 (success), expected -1 (Connection refused)

## bind() follows a dangling symbolic link and creates the socket at its target

- Line 858, medium, ran on Windows.
- Problem: bind() resolves the name with PC_SYM_FOLLOW. If the name is a symbolic link whose target doesn't exist, it creates the socket's file there. POSIX says that bind() must fail with EADDRINUSE if the name is a symbolic link, which also protects from links that others put into /tmp.
- Example: symlink ("target", "link"), then bind() to "link". Actual: 0, and "target" is a socket. Expected: -1 with EADDRINUSE.
- Fix: Use PC_SYM_NOFOLLOW there. (Tried.)
- Run: `./run fhandler-socket_local/symlink.c`
- Printed:

		BUG: bind() to a dangling symbolic link: 0 (success), it has created the target: yes, expected -1 (Address already in use)

## recvfrom() with a short address buffer fails with EFAULT, and then poll() misses waiting datagrams

- Line 1330, low, ran on Windows. The list has it at winsup/cygwin/fhandler/socket_inet.cc:1521, because [that file](../fhandler-socket_inet/bugs.md) has the same bug.
- Problem: recv_internal() gives the program's buffer to WSARecvFrom(), which fails if it has less than 16 bytes, while POSIX says that the address is cut off. By then, the recorded FD_READ is already cleared, and Winsock doesn't send another one after this failure. So poll() and a blocking recv() don't notice the datagrams that are still there.
- Example: Three datagrams are waiting; socklen_t len = 10; recvfrom (fd, buf, 4, 0, &from, &len), then poll() for POLLIN. Actual: -1 with EFAULT, then poll() times out. Expected: 4, then 1.
- Fix: Let WSARecvFrom() write to a local sockaddr_storage, and copy as much of the resulting name as fits into the program's buffer.
- Also in: fhandler/socket_inet.cc
- Run: `./run fhandler-socket_local/fromlen.c`
- Printed:

		BUG: recvfrom() with *fromlen = 10: -1 (Bad address), expected 4 / BUG: 2 or 3 datagrams are still there, and poll() returns 0 after up to 2 s, expected 1

## After bind() has failed once, the socket can't be bound to another name

- Line 873, low, ran on Windows.
- Problem: bind() first binds the TCP or UDP socket, and then creates the file. If the directory doesn't exist or isn't writable, creating the file fails, but the underlying socket stays bound. So each later bind() fails with EINVAL.
- Example: bind() to "missing/x" fails with ENOENT, then bind() the same socket to "other". Actual: -1 with EINVAL. Expected: 0.
- Fix: Ignore WSAEINVAL from ::bind () if get_sun_path () is still NULL, and go on with the port that the socket already has. (Tried.)
- Run: `./run fhandler-socket_local/rebind.c`
- Printed:

		BUG: bind() in a missing directory: -1 (No such file or directory), then elsewhere: -1 (Invalid argument), expected 0

## connect() and sendto() ignore the length of the name, and bind() refuses one-character names

- Line 91, low, ran on Windows.
- Problem: get_inet_addr_local() reads the name up to the next NUL, not up to the given length, so it also reads what follows the name, or even what follows the sockaddr_un. bind() respects the length, so a socket with a name of 108 characters can be created but not reached. And bind() in line 842 takes a one-character name without a NUL for an empty one.
- Example: sun_path is "nameGARBAGE" and the length covers only "name": connect() fails with ENOENT, expected 0. With sun_path "s", bind (fd, &addr, SUN_LEN (&addr)) also fails with ENOENT, expected 0.
- Fix: Copy at most MIN (inlen - 2, UNIX_PATH_MAX) characters of the name into a local buffer with a NUL, as bind() does, also for set_peer_sun_path (). In bind(), only refuse len < 1 and an empty name. (Tried.)
- Run: `./run fhandler-socket_local/length.c`
- Printed:

		BUG: connect() with a length that ends after the name: -1 (No such file or directory), expected 0 / BUG: name of 108 characters: bind() 0, then connect() -1 (No such file or directory), expected 0

## Two bind() calls for one name at the same time: one fails with EEXIST, not EADDRINUSE

- Line 920, low, ran on Windows.
- Problem: If the file appears after bind() has checked for it, NtCreateFile() fails with STATUS_OBJECT_NAME_COLLISION. The code looks at io.Information instead, which Windows doesn't set when the call fails. So bind() returns EEXIST, which programs that handle "another instance is already running" don't expect.
- Example: Two threads bind different sockets to the same name at once. Actual: one fails with EEXIST, 100 of 100 times. Expected: EADDRINUSE.
- Fix: Check for status == STATUS_OBJECT_NAME_COLLISION instead of io.Information == FILE_EXISTS. (Tried.)
- Run: `./run fhandler-socket_local/eexist.c`
- Printed:

		BUG: bind() has failed 100 times with EEXIST, 0 times with EADDRINUSE, expected only EADDRINUSE

## A socket's file opened with O_PATH breaks poll() and makes fork() print errors

- Line 722, low, ran on Windows.
- Problem: The class treats O_PATH descriptors as files in close(), dup() and fcntl(), but not in select_read() and fixup_after_fork(), which use the socket's event and mutex although there are none. So poll() reports POLLIN, or fails with EFAULT, instead of returning POLLNVAL. With O_CLOEXEC, each child prints two error messages to stderr after fork().
- Example: fd = open ("sock", O_PATH | O_CLOEXEC); poll (fd, POLLIN); fork (). Actual: POLLIN, and "fork_fixup: ... Win32 error 6, handle wsock_mtx<0x0>" on stderr. Expected: POLLNVAL, and no output.
- Fix: Override fixup_after_fork () and fixup_after_exec () in fhandler_socket_local, and call those of fhandler_base if O_PATH is set. Let poll() return POLLNVAL and select() EBADF for O_PATH descriptors.
- Run: `./run fhandler-socket_local/opath.c`
- Printed:

		BUG: fork() has printed "      0 [main] opath 857 fhandler_base::fork_fixup: /test/op - Win32 error 6, handle wsock_mtx<0x0>

## If the table of sockets is almost full, each failed socketpair() blocks a slot for good

- Line 395, low, ran on Windows.
- Problem: All processes together can have 2048 sockets. If there is only one free slot, the first socket of socketpair() gets it, and the second one fails with ENOBUFS. The error path then doesn't close the event and the mutex of the first one, so its slot stays in use until the process ends, and two handles leak.
- Example: Open sockets until ENOBUFS, then 20 times: close one and call socketpair(). Actual: afterwards, no new socket is possible. Expected: 20 are.
- Fix: If fh_out->set_socket_handle () fails, call fhandler_socket_wsock::close () for the first socket instead of only closing insock. (Tried.)
- Run: `T=60 ./run fhandler-socket_local/pairleak.c`
- Printed:

		BUG: after closing 20 others, with a socketpair() after each, 0 new ones were possible, expected 20

## Each connect() of a datagram socket leaks the name of the last peer

- Line 1505, low, ran on Windows.
- Problem: set_peer_sun_path() allocates a copy of the name in the Cygwin heap and never frees the previous one. Datagram sockets may call connect() any number of times, and stream sockets again after each failure. The Cygwin heap never shrinks, and each child process gets a copy of it.
- Example: 100000 times connect() of one datagram socket to a name of 100 characters. Actual: the Cygwin heap grows by 11 MB. Expected: no growth.
- Fix: Free the old string after storing the new one. Another thread might be in getpeername() with the old one, so either take a lock, or use a fixed buffer of UNIX_PATH_MAX bytes in the fhandler.
- Run: `T=60 ./run fhandler-socket_local/leak.c`
- Printed:

		BUG: 100000 connect() calls: the Cygwin heap has grown from 3072 to 14208 KB, expected no growth

## sendto() from a datagram socket to the name of a stream socket succeeds

- Line 1434, low, ran on Windows.
- Problem: connect() compares the type of the socket in the file with its own, but sendto() and sendmsg() don't. So the datagram goes to the UDP port with the same number as the server's TCP port. It gets lost, or reaches an unrelated program.
- Example: sendto() from an AF_UNIX datagram socket to the name of a listening stream socket. Actual: 1. Expected: -1 with EPROTOTYPE.
- Fix: In sendto() and sendmsg(), pass &type to get_inet_addr_local (), and fail with EPROTOTYPE if it isn't the type of the socket.
- Run: `./run fhandler-socket_local/dgtype.c`
- Printed:

		BUG: sendto() a stream socket: 1 (success), expected -1 (Protocol wrong type for socket)

## recv() with MSG_WAITALL fails with EOPNOTSUPP on a datagram socket

- Line 1280, low, ran on Windows. The list has it at winsup/cygwin/fhandler/socket_inet.cc:1430, because [that file](../fhandler-socket_inet/bugs.md) has the same bug.
- Problem: recv_internal() refuses MSG_WAITALL for anything but stream sockets. On Linux, the flag has no effect on datagram sockets, as recv(2) says, and recv() returns the next datagram.
- Example: recv (fd, buf, 4, MSG_WAITALL) on a datagram socket with a waiting datagram. Actual: -1 with EOPNOTSUPP. Expected: 4.
- Fix: Set waitall = false for sockets that aren't stream sockets, instead of failing.
- Also in: fhandler/socket_inet.cc
- Run: `./run fhandler-socket_local/waitall.c`
- Printed:

		BUG: recv (MSG_WAITALL) on a datagram socket: -1 (Operation not supported), expected 4

## After shutdown (SHUT_RD), data that had already arrived can't be read

- Line 1293, low, ran on Windows.
- Problem: Once SHUT_RD was called, recv_internal() returns 0 for stream sockets without looking for data, and Winsock would refuse to read, too. On Linux, recv() first returns what had arrived before. So a program loses data if one thread calls shutdown() to end another one that reads.
- Example: The peer writes 4 bytes, then shutdown (fd, SHUT_RD) and recv (fd, buf, 4, 0). Actual: 0. Expected: 4.
- Fix: Don't call Winsock's shutdown() with SD_RECEIVE for these sockets, only note it, and let recv_internal() return 0 only if nothing is there (MSG_DONTWAIT).
- Run: `./run fhandler-socket_local/shutrd.c`
- Printed:

		BUG: recv() of what was there before shutdown (SHUT_RD): 0, expected 4

## connect() with AF_UNSPEC and a length of 2 doesn't disconnect a datagram socket

- Line 975, low, ran on Windows. The list has it at winsup/cygwin/fhandler/socket_inet.cc:1064, because [that file](../fhandler-socket_inet/bugs.md) has the same bug.
- Problem: To disconnect a datagram socket, connect() passes the program's length to Winsock, which wants at least 16. On Linux, the length of sa_family is enough.
- Example: struct sockaddr a = { AF_UNSPEC }; connect (fd, &a, sizeof a.sa_family) on a connected datagram socket. Actual: -1 with EFAULT, and it stays connected. Expected: 0.
- Fix: Set namelen = sizeof (struct sockaddr_in) when reset is true.
- Also in: fhandler/socket_inet.cc
- Run: `./run fhandler-socket_local/unspec.c`
- Printed:

		BUG: connect (AF_UNSPEC) with a length of 2: -1 (Bad address), expected 0

## socket() and socketpair() refuse the protocol PF_UNIX

- Line 244, low, ran on Windows.
- Problem: Both functions only accept 0 as the protocol. Linux also accepts PF_UNIX (1) for Unix domain sockets.
- Example: socket (AF_UNIX, SOCK_STREAM, PF_UNIX). Actual: -1 with EPROTONOSUPPORT. Expected: a descriptor.
- Fix: Accept PF_UNIX, too, in the checks in lines 244 and 294, and always pass 0 to Winsock.
- Run: `./run fhandler-socket_local/protocol.c`
- Printed:

		BUG: socket (AF_UNIX, SOCK_STREAM, PF_UNIX): Protocol not supported, expected a descriptor

## What else was checked

I read the whole file and what it uses in socket_inet.cc, net.cc and select.cc, and every bug here was shown with the real DLL, while the same programs print ok on Linux (except cred.c, stolen.c, udp.c, pairleak.c and leak.c, which only run on Cygwin); fixes.patch in my directory has the tentative fixes that worked. These suspicions were wrong: bind() ignoring the umask (only default ACLs do that), SO_RCVBUF of 0, empty reads, MSG_WAITALL with several buffers, and chmod(), chown(), link() and utimensat() on a socket's file. I left out what ai-notes already lists (such as a blocking connect() with FIOASYNC), missing features (descriptor passing, SOCK_SEQPACKET, abstract names), and datagrams over 64 KB, which Windows can't send. Not settled, and not this file's: with several hundred signals per second from another process, a server sometimes hung in sig_send() (sigproc.cc:851, waiting for pack.wakeup) while the signal thread was idle.
