/* inet.c: what TCP and UDP sockets do

   How they get connected is in inet-connect.c, and what happens if several
   threads or processes use the same socket in inet-threads.c. */

#include "socket.h"

/* ---- send() and recv() ---- */

/* When receive_late() begins */
static volatile double begin_receiving;

static void *
receive_late (void *fd)
{
  while (now () < begin_receiving)
    {
      sleep_ms (10);
    }
  return receive_numbers (fd);
}

FIX (send_timeout, 30, "send() leaves nothing out after a timeout")
{
  int pair[2];
  struct timeval timeout = { 0, 100000 };

  connect_pair (pair, 16384);
  set_option (pair[0], SO_SNDTIMEO, &timeout, sizeof timeout);
  make_numbers ();
  begin_receiving = 1e99;
  pthread_t receiver = start_thread (receive_late, &pair[1]);
  /* This is long after the timeout.  Official DLLs try to send the other pieces
     then, and wait for each. */
  begin_receiving = now () + 500;
  ssize_t sent = send (pair[0], numbers, sizeof numbers, 0);
  CHECK (sent > 0 && sent < (ssize_t) sizeof numbers);
  check_received (pair[0], receiver, sent);
}

/* Send with small buffers while a thread receives. */
static void
check_order (bool nonblocking, int flags)
{
  int pair[2];
  connect_pair (pair, 16384);
  set_nonblocking (pair[0], nonblocking);
  make_numbers ();
  pthread_t receiver = start_thread (receive_numbers, &pair[1]);
  send_numbers (pair[0], flags);
  check_received (pair[0], receiver, sizeof numbers);
  close (pair[1]);
}

FIX (send_dontwait, 30, "send() with MSG_DONTWAIT leaves nothing out")
{
  for (int i = 0; i < 10; i++)
    {
      check_order (false, MSG_DONTWAIT);
    }
}

TEST (send_nonblocking, 30, "send() to a nonblocking socket leaves nothing out")
{
  check_order (true, 0);
}

TEST (writev, 30, "writev() sends pieces of any size in the right order")
{
  static const size_t sizes[] = { 1, 0, 16383, 16384, 16385, 7, 50000, 3 };
  enum { PIECES = sizeof sizes / sizeof *sizes };
  int pair[2];
  size_t sent = 0;

  connect_pair (pair, 16384);
  make_numbers ();
  pthread_t receiver = start_thread (receive_numbers, &pair[1]);
  while (sent < sizeof numbers - 100000)
    {
      struct iovec pieces[PIECES];
      size_t end = sent;
      for (int i = 0; i < PIECES; i++)
	{
	  pieces[i] = (struct iovec) { (char *) numbers + end, sizes[i] };
	  end += sizes[i];
	}
      ssize_t n = writev (pair[0], pieces, PIECES);
      CHECK (n > 0);
      sent += n;
    }
  check_received (pair[0], receiver, sent);
}

TEST (full, 30, "poll() and send() know whether a socket is full")
{
  int pair[2];
  connect_pair (pair, 16384);
  size_t sent = fill (pair[0]);
  CHECK (FAILS (send (pair[0], "x", 1, MSG_DONTWAIT), EAGAIN));
  set_nonblocking (pair[0], true);
  CHECK (FAILS (write (pair[0], "x", 1), EAGAIN));
  CHECK (!writable (pair[0], 0));

  static char data[65536];
  for (size_t bytes = 0; bytes < sent; )
    {
      ssize_t n = recv (pair[1], data, sizeof data, 0);
      CHECK (n > 0);
      bytes += n;
    }
  CHECK (writable (pair[0], SOON));
  check_connected (pair);
}

/* Check that a call ends after its timeout of a second, and not much later.  A
   busy machine can delay it, so one good attempt of three is enough. */
static void
check_timeout (int fd, int option, ssize_t (*call) (int))
{
  struct timeval timeout = { 1, 0 };
  double took;
  int attempts = 0;

  set_option (fd, option, &timeout, sizeof timeout);
  do
    {
      CHECK (attempts++ < 3);
      double begin = now ();
      CHECK (FAILS (call (fd), EAGAIN));
      took = now () - begin;
      CHECK (took > 995);
    }
  while (took > 1150);
}

FIX (recv_timeout, 30, "recv() keeps to SO_RCVTIMEO")
{
  int pair[2];
  connect_pair (pair, 0);
  check_timeout (pair[0], SO_RCVTIMEO, receive_byte);
}

FIX (send_timeout_exact, 30, "send() keeps to SO_SNDTIMEO")
{
  int pair[2];
  connect_pair (pair, 16384);
  fill (pair[0]);
  check_timeout (pair[0], SO_SNDTIMEO, send_byte);
}

static pid_t forked;

static void
fork_in_handler (int signal UNUSED)
{
  forked = fork ();
}

static void
write_later (void *fd)
{
  sleep_ms (1000);
  CHECK (write (*(int *) fd, "xx", 2) == 2);
}

FIX (forked_in_read, 30, "a signal handler can call fork() during read()")
{
  for (int i = 0; i < 2; i++)
    {
      int fds[2];
      char c;
      if (i == 0)
	{
	  connect_pair (fds, 0);
	}
      else
	{
	  CHECK (pipe (fds) == 0);
	}
      pid_t writer = start_child (write_later, &fds[1]);
      set_alarm (fork_in_handler, SA_RESTART, 200, 0);
      CHECK (read (fds[0], &c, 1) == 1);
      if (forked == 0)
	{
	  _exit (0);
	}
      CHECK (succeeds (forked));
      CHECK (succeeds (writer));
    }
}

TEST (peek, 30, "MSG_PEEK leaves the data there")
{
  int pair[2];
  char data[10];
  connect_pair (pair, 0);
  CHECK (send (pair[1], "hello", 5, 0) == 5);
  for (int i = 0; i < 2; i++)
    {
      CHECK (readable (pair[0], SOON));
      CHECK (recv (pair[0], data, sizeof data, MSG_PEEK) == 5);
    }
  CHECK (recv (pair[0], data, 2, 0) == 2 && memcmp (data, "he", 2) == 0);
  CHECK (readable (pair[0], SOON));
  CHECK (recv (pair[0], data, sizeof data, 0) == 3
	 && memcmp (data, "llo", 3) == 0);
  CHECK (!readable (pair[0], 0));
  CHECK (FAILS (recv (pair[0], data, 1, MSG_DONTWAIT | MSG_PEEK), EAGAIN));
}

/* Send "hello" in two pieces. */
static void *
send_slowly (void *fd)
{
  CHECK (send (*(int *) fd, "he", 2, 0) == 2);
  sleep_ms (100);
  CHECK (send (*(int *) fd, "llo", 3, 0) == 3);
  return NULL;
}

TEST (waitall, 30, "MSG_WAITALL waits until the buffers are full")
{
  int pair[2];
  char a[3], b[2], c[5] = "";
  struct iovec buffers[] = { { a, sizeof a }, { b, sizeof b } };
  struct msghdr message = { .msg_iov = buffers, .msg_iovlen = 2 };
  struct timeval timeout = { 0, 100000 };

  connect_pair (pair, 0);
  start_thread (send_slowly, &pair[1]);
  CHECK (recvmsg (pair[0], &message, MSG_WAITALL) == 5);
  CHECK (memcmp (a, "hel", 3) == 0 && memcmp (b, "lo", 2) == 0);

  /* After a timeout, it returns what is there. */
  set_option (pair[0], SO_RCVTIMEO, &timeout, sizeof timeout);
  CHECK (send (pair[1], "abc", 3, 0) == 3);
  CHECK (recv (pair[0], c, sizeof c, MSG_WAITALL) == 3);
  CHECK (memcmp (c, "abc", 3) == 0);
}

FIX (waitall_ends, 30, "MSG_WAITALL ignores empty buffers, and ends at EOF")
{
  int pair[2];
  char data[5];
  struct iovec buffers[] = { { data, 2 }, { data, 0 } };
  struct msghdr message = { .msg_iov = buffers, .msg_iovlen = 2 };

  connect_pair (pair, 0);
  CHECK (send (pair[1], "abcd", 4, 0) == 4);
  CHECK (recvmsg (pair[0], &message, MSG_WAITALL) == 2);
  CHECK (close (pair[1]) == 0);
  CHECK (recv (pair[0], data, sizeof data, MSG_WAITALL) == 2);
  CHECK (memcmp (data, "cd", 2) == 0);
  CHECK (recv (pair[0], data, sizeof data, MSG_WAITALL) == 0);
}

TEST (urgent, 30, "MSG_OOB sends SIGURG, and recv() can get the byte")
{
  int pair[2];
  char data[10];

  signal (SIGURG, count_signal);
  connect_pair (pair, 0);
  CHECK (fcntl (pair[0], F_SETOWN, getpid ()) == 0);
  CHECK (FAILS (recv (pair[0], data, 1, MSG_OOB), EINVAL));
  CHECK (send (pair[1], "abc", 3, 0) == 3);
  CHECK (send (pair[1], "!", 1, MSG_OOB) == 1);
  /* The signal interrupts poll(). */
  struct pollfd p = { pair[0], POLLPRI, 0 };
  while (poll (&p, 1, SOON) == -1)
    {
      CHECK (errno == EINTR);
    }
  CHECK (p.revents == POLLPRI);
  CHECK (signals == 1);
  CHECK (recv (pair[0], data, 1, MSG_OOB) == 1 && *data == '!');
  CHECK (recv (pair[0], data, sizeof data, 0) == 3);
  CHECK (memcmp (data, "abc", 3) == 0);
  CHECK (FAILS (recv (pair[0], data, 1, MSG_OOB), EINVAL));
  CHECK (poll_one (pair[0], POLLIN | POLLPRI, 0) == 0);
}

TEST (urgent_inline, 30, "read() gets the urgent byte with SO_OOBINLINE")
{
  int pair[2], on = 1;
  char data[4];
  size_t bytes = 0;

  connect_pair (pair, 0);
  set_option (pair[0], SO_OOBINLINE, &on, sizeof on);
  CHECK (send (pair[1], "abc", 3, 0) == 3);
  CHECK (send (pair[1], "!", 1, MSG_OOB) == 1);
  /* Cygwin returns this byte first, Linux last. */
  while (bytes < sizeof data)
    {
      ssize_t n = read (pair[0], data + bytes, sizeof data - bytes);
      CHECK (n > 0);
      bytes += n;
    }
  CHECK (memchr (data, '!', sizeof data));
}

TEST (sigio, 30, "a socket with FIOASYNC sends SIGIO if something arrives")
{
  int pair[2], on = 1;
  connect_pair (pair, 0);
  signal (SIGIO, count_signal);
  CHECK (fcntl (pair[0], F_SETOWN, getpid ()) == 0);
  CHECK (ioctl (pair[0], FIOASYNC, &on) == 0);
  signals = 0;
  CHECK (send_byte (pair[1]) == 1);
  while (!signals)
    {
      sleep_ms (10);
    }
  CHECK (receive_byte (pair[0]) == 1);
}

TEST (datagrams, 30, "sendto() and recvfrom() keep datagrams apart")
{
  int receiver = new_server (SOCK_DGRAM), sender = new_socket (SOCK_DGRAM);
  struct sockaddr *to = (struct sockaddr *) &server;
  struct sockaddr_in from;
  socklen_t size = sizeof server;
  char data[10];

  CHECK (!readable (receiver, 0));
  CHECK (writable (sender, 0));
  CHECK (FAILS (recv (receiver, data, 1, MSG_DONTWAIT), EAGAIN));
  CHECK (sendto (sender, "hello", 5, 0, to, size) == 5);
  CHECK (sendto (sender, "", 0, 0, to, size) == 0);
  CHECK (sendto (sender, "abc", 3, 0, to, size) == 3);
  CHECK (sendto (sender, "x", 1, 0, to, size) == 1);

  size = sizeof from;
  CHECK (readable (receiver, SOON));
  CHECK (recvfrom (receiver, data, sizeof data, 0, (struct sockaddr *) &from,
		   &size) == 5);
  CHECK (size == sizeof from);
  CHECK (from.sin_addr.s_addr == htonl (INADDR_LOOPBACK));
  CHECK (memcmp (data, "hello", 5) == 0);
  CHECK (recv (receiver, data, sizeof data, 0) == 0);
  CHECK (recv (receiver, data, 2, 0) == 2);	/* It drops the rest. */
  CHECK (recv (receiver, data, sizeof data, 0) == 1 && *data == 'x');

  CHECK (sendto (receiver, "y", 1, 0, (struct sockaddr *) &from, size) == 1);
  CHECK (recv (sender, data, sizeof data, 0) == 1 && *data == 'y');
}

static uint16_t
checksum (const uint16_t *data, int size)
{
  unsigned sum = 0;
  for (; size > 0; size -= 2)
    {
      sum += *data++;
    }
  sum = (sum & 0xffff) + (sum >> 16);
  return ~(sum + (sum >> 16));
}

FIX (udp_hops, 30, "recv() goes on if a datagram has run out of hops")
{
  /* What a router sends then: an ICMP header, the IP header of the datagram,
     and the UDP header */
  struct
  {
    uint8_t type, code;
    uint16_t sum;
    uint32_t unused;
    uint8_t version, tos;
    uint16_t length, id, offset;
    uint8_t ttl, protocol;
    uint16_t ip_sum;
    uint32_t source, destination;
    uint16_t source_port, destination_port, udp_length, udp_sum;
  } icmp = { .type = 11, .version = 0x45, .length = htons (36), .ttl = 1,
	     .protocol = IPPROTO_UDP, .udp_length = htons (16) };
  int fd = new_server (SOCK_DGRAM), other = new_socket (SOCK_DGRAM);
  int router = socket (AF_INET, SOCK_RAW, IPPROTO_ICMP);
  struct sockaddr_in to = server;

  to.sin_port = htons (33434);
  CHECK (sendto (fd, "hello", 5, 0, (struct sockaddr *) &to, sizeof to) == 5);
  icmp.source = icmp.destination = server.sin_addr.s_addr;
  icmp.source_port = server.sin_port;
  icmp.destination_port = to.sin_port;
  icmp.ip_sum = checksum ((uint16_t *) &icmp.version, 20);
  icmp.sum = checksum ((uint16_t *) &icmp, sizeof icmp);
  if (sendto (router, &icmp, sizeof icmp, 0, (struct sockaddr *) &server,
	      sizeof server) != sizeof icmp)
    {
      SKIP ("Only an administrator can send ICMP messages");
    }
  CHECK (!readable (fd, 200));
  CHECK (FAILS (recv (fd, &icmp, 1, MSG_DONTWAIT), EAGAIN));
  CHECK (connect_to_server (other) == 0);
  check_transfer (other, fd);
}

TEST (udp_connect, 30, "connect() sets the peer of a UDP socket, or removes it")
{
  int a = new_server (SOCK_DGRAM), b = new_socket (SOCK_DGRAM);
  struct sockaddr none = { .sa_family = AF_UNSPEC };
  struct sockaddr_in address;
  socklen_t size = sizeof address;

  CHECK (FAILS (getpeername (b, (struct sockaddr *) &address, &size),
		ENOTCONN));
  for (int i = 0; i < 2; i++)
    {
      CHECK (connect_to_server (b) == 0);
      CHECK (getpeername (b, (struct sockaddr *) &address, &size) == 0);
      CHECK (address.sin_port == server.sin_port);
      check_transfer (b, a);
    }
  CHECK (connect (b, &none, sizeof none) == 0);
  CHECK (FAILS (getpeername (b, (struct sockaddr *) &address, &size),
		ENOTCONN));
  CHECK (send_byte (b) == -1);
}

TEST (udp_segment, 30, "sendmsg() with UDP_SEGMENT sends several datagrams")
{
  int receiver = new_server (SOCK_DGRAM), sender = new_socket (SOCK_DGRAM);
  char data[250] = "";
  CHECK (send_segments (sender, data, 250) == 250);
  CHECK (connect_to_server (sender) == 0);
  CHECK (send (sender, data, 250, 0) == 250);	/* This stays in one piece. */
  CHECK (recv (receiver, data, sizeof data, 0) == 100);
  CHECK (recv (receiver, data, sizeof data, 0) == 100);
  CHECK (recv (receiver, data, sizeof data, 0) == 50);
  CHECK (recv (receiver, data, sizeof data, 0) == 250);
}

FIX (recv_unconnected, 30, "recv() fails if a TCP socket isn't connected")
{
  int new = new_socket (SOCK_STREAM), bound = new_server (SOCK_STREAM);
  int failed = new_socket (SOCK_STREAM);
  CHECK (FAILS (connect_to_server (failed), ECONNREFUSED));
  int listener = new_listener (1);
  int fds[] = { new, bound, failed, listener };

  for (int i = 0; i < 8; i++)
    {
      char c;
      int fd = fds[i % 4];
      struct iovec buffer = { &c, 1 };
      struct msghdr message = { .msg_iov = &buffer, .msg_iovlen = 1 };
      set_nonblocking (fd, i < 4);
      CHECK (FAILS (recv (fd, &c, 1, 0), ENOTCONN));
      CHECK (FAILS (recv (fd, &c, 1, MSG_PEEK), ENOTCONN));
      CHECK (FAILS (read (fd, &c, 1), ENOTCONN));
      CHECK (FAILS (recvmsg (fd, &message, 0), ENOTCONN));
    }
}

TEST (send_unconnected, 30, "send() fails if a TCP socket isn't connected")
{
  int fd = new_socket (SOCK_STREAM);
  signal (SIGPIPE, SIG_IGN);
  /* Cygwin says ENOTCONN. */
  CHECK (send_byte (fd) == -1 && (errno == EPIPE || errno == ENOTCONN));
}

TEST (invalid_pointer, 30, "a socket still works after an invalid pointer")
{
  int pair[2];
  char c;
  socklen_t size = sizeof server;
  struct iovec buffer = { invalid, 10 };
  struct msghdr message = { .msg_iov = &buffer, .msg_iovlen = 1 };

  connect_pair (pair, 0);
  CHECK (send_byte (pair[1]) == 1);
  CHECK (readable (pair[0], SOON));
  for (int i = 0; i < 2; i++)
    {
      CHECK (FAILS (send (pair[0], invalid, 10, 0), EFAULT));
      CHECK (FAILS (sendmsg (pair[0], &message, 0), EFAULT));
      CHECK (FAILS (sendmsg (pair[0], invalid, 0), EFAULT));
      CHECK (FAILS (recvmsg (pair[0], invalid, 0), EFAULT));
      CHECK (FAILS (getsockname (pair[0], invalid, &size), EFAULT));
      CHECK (FAILS (getpeername (pair[0], invalid, &size), EFAULT));
      CHECK (FAILS (setsockopt (pair[0], SOL_SOCKET, SO_RCVBUF, invalid, 4),
		    EFAULT));
      CHECK (FAILS (connect (new_socket (SOCK_STREAM), invalid, size),
		    EFAULT));
    }
  CHECK (recv (pair[0], &c, 1, 0) == 1 && c == 'x');
  check_connected (pair);
}

TEST (not_a_socket, 30, "calls for sockets fail with other descriptors")
{
  int fds[2], closed = dup (0);
  socklen_t size = sizeof server;
  struct sockaddr *address = (struct sockaddr *) &server;

  CHECK (pipe (fds) == 0);
  CHECK (closed >= 0 && close (closed) == 0);
  for (int i = 0; i < 2; i++)
    {
      int fd = i ? fds[0] : closed, error = i ? ENOTSOCK : EBADF;
      struct msghdr message = { 0 };
      char c;
      CHECK (FAILS (recv (fd, &c, 1, 0), error));
      CHECK (FAILS (send_byte (fd), error));
      CHECK (FAILS (recvfrom (fd, &c, 1, 0, NULL, NULL), error));
      CHECK (FAILS (sendto (fd, &c, 1, 0, NULL, 0), error));
      CHECK (FAILS (recvmsg (fd, &message, 0), error));
      CHECK (FAILS (sendmsg (fd, &message, 0), error));
      CHECK (FAILS (accept (fd, NULL, NULL), error));
      CHECK (FAILS (accept4 (fd, NULL, NULL, 0), error));
      CHECK (FAILS (bind (fd, address, size), error));
      CHECK (FAILS (bindresvport (fd, NULL), error));
      CHECK (FAILS (listen (fd, 1), error));
      CHECK (FAILS (connect_to_server (fd), error));
      CHECK (FAILS (shutdown (fd, SHUT_RD), error));
      CHECK (FAILS (getsockname (fd, address, &size), error));
      CHECK (FAILS (getpeername (fd, address, &size), error));
      CHECK (FAILS (getsockopt (fd, SOL_SOCKET, SO_ERROR, &c, &size), error));
      CHECK (FAILS (setsockopt (fd, SOL_SOCKET, SO_RCVBUF, &size, 4), error));
    }
}

/* ---- bindresvport() ---- */

/* Bind a socket to a port between 600 and 1023, and return the port. */
static int
bind_reserved (int fd)
{
  struct sockaddr_in address = { .sin_family = AF_INET };
  if (bindresvport (fd, &address) != 0)
    {
      CHECK (errno == EACCES);
      SKIP ("needs root");
    }
  return ntohs (address.sin_port);
}

static void *
bind_shared (void *ports)
{
  for (int i = 0; i < 10; i++)
    {
      int fd = new_socket (SOCK_DGRAM), yes = 1;
      set_option (fd, SO_REUSEADDR, &yes, sizeof yes);
      __sync_fetch_and_add ((char *) ports + bind_reserved (fd), 1);
    }
  return NULL;
}

TEST (bindresvport, 30, "bindresvport() gives each thread other ports")
{
  /* With SO_REUSEADDR, bind() doesn't fail if they get the same one. */
  static char ports[1024];
  pthread_t threads[8];
  for (int i = 0; i < 8; i++)
    {
      threads[i] = start_thread (bind_shared, ports);
    }
  for (int i = 0; i < 8; i++)
    {
      CHECK (pthread_join (threads[i], NULL) == 0);
    }
  for (int i = 0; i < 1024; i++)
    {
      CHECK (ports[i] <= 1);
    }
}

static void *
bind_forever (void *unused UNUSED)
{
  for (;;)
    {
      int fd = new_socket (SOCK_STREAM);
      bind_reserved (fd);
      close (fd);
    }
  return NULL;
}

static void
bind_in_threads (void *unused)
{
  for (int i = 0; i < 7; i++)
    {
      start_thread (bind_forever, NULL);
    }
  bind_forever (unused);
}

RARE (bindresvport_killed, 30, "a process can be killed while it uses it")
{
  bind_reserved (new_socket (SOCK_STREAM));
  for (int i = 0; i < 5; i++)
    {
      pid_t pid = start_child (bind_in_threads, NULL);
      sleep_ms (100);
      kill (pid, SIGKILL);
      CHECK (waitpid (pid, NULL, 0) == pid);
      bind_reserved (new_socket (SOCK_STREAM));
    }
}

/* ---- shutdown() ---- */

TEST (shutdown_write, 30, "after SHUT_WR, only the other direction works")
{
  int pair[2];
  char c;
  connect_pair (pair, 0);
  signal (SIGPIPE, count_signal);
  CHECK (send_byte (pair[0]) == 1);
  CHECK (shutdown (pair[0], SHUT_WR) == 0);
  CHECK (recv (pair[1], &c, 1, 0) == 1);
  CHECK (readable (pair[1], SOON));
  CHECK (recv (pair[1], &c, 1, 0) == 0);
  CHECK (recv (pair[1], &c, 1, 0) == 0);
  check_transfer (pair[1], pair[0]);

  CHECK (FAILS (send (pair[0], "x", 1, MSG_NOSIGNAL), EPIPE));
  CHECK (signals == 0);
  CHECK (FAILS (send_byte (pair[0]), EPIPE));
  CHECK (signals == 1);
}

static void *
send_until_reset (void *fd)
{
  CHECK (send (*(int *) fd, "x", 1, MSG_NOSIGNAL) == -1);
  CHECK (errno == EPIPE || errno == ECONNRESET || errno == ECONNABORTED);
  return NULL;
}

FIX (shutdown_full, 15, "send() waits for space after the peer's SHUT_WR")
{
  int pair[2];
  struct timeval timeout = { 0, 100000 }, none = { 0, 0 };
  connect_pair (pair, 16384);
  CHECK (shutdown (pair[1], SHUT_WR) == 0);
  CHECK (readable (pair[0], SOON) && receive_byte (pair[0]) == 0);
  fill (pair[0]);
  set_option (pair[0], SO_SNDTIMEO, &timeout, sizeof timeout);
  CHECK (FAILS (send_byte (pair[0]), EAGAIN));
  set_option (pair[0], SO_SNDTIMEO, &none, sizeof none);

  double used = cpu_ms ();
  pthread_t thread = start_thread (send_until_reset, &pair[0]);
  CHECK (!ends (thread, 300));
  CHECK (cpu_ms () - used < 150);
  reset (pair[1]);
  CHECK (ends (thread, SOON));
}

TEST (shutdown_read, 30, "after SHUT_RD, recv() returns 0 at once")
{
  int pair[2];
  char c;
  connect_pair (pair, 0);
  CHECK (shutdown (pair[0], SHUT_RD) == 0);
  /* Linux reports POLLIN, Cygwin POLLHUP. */
  CHECK (poll_one (pair[0], POLLIN, SOON) != 0);
  CHECK (recv (pair[0], &c, 1, 0) == 0);
  CHECK (recv (pair[0], &c, 1, MSG_DONTWAIT) == 0);
  check_transfer (pair[0], pair[1]);
}

FIX (shutdown_first, 30, "after SHUT_RD, connect() works, and recv() returns")
{
  int listener = new_listener (1), pair[2] = { new_socket (SOCK_STREAM) };
  char c;

  /* Linux says ENOTCONN, but it has an effect. */
  shutdown (pair[0], SHUT_RD);
  CHECK (connect_to_server (pair[0]) == 0);
  CHECK ((pair[1] = accept (listener, NULL, NULL)) >= 0);
  CHECK (recv (pair[0], &c, 1, 0) == 0);
  CHECK (recv (pair[0], &c, 1, MSG_DONTWAIT) == 0);
  check_transfer (pair[0], pair[1]);

  /* It still gets what arrives. */
  CHECK (send_byte (pair[1]) == 1);
  double end = now () + SOON;
  while (recv (pair[0], &c, 1, 0) == 0)
    {
      CHECK (now () < end);
    }
  CHECK (c == 'x');
  CHECK (recv (pair[0], &c, 1, 0) == 0);
}

TEST (shutdown_listener, 30, "accept() fails after SHUT_RD")
{
  int listener = new_listener (1);
  CHECK (shutdown (listener, SHUT_RD) == 0);
  CHECK (FAILS (accept (listener, NULL, NULL), EINVAL));
  CHECK (FAILS (accept (listener, NULL, NULL), EINVAL));
}

/* ---- poll() and select() ---- */

/* Wait until poll() reports these events, and check that select() agrees. */
static void
check_events (int fd, int events)
{
  double end = now () + SOON;
  while (poll_one (fd, POLLIN | POLLOUT | POLLPRI, 0) != events)
    {
      CHECK (now () < end);
      sleep_ms (10);
    }
  fd_set sets[3];
  struct timeval none = { 0, 0 };
  for (int i = 0; i < 3; i++)
    {
      FD_ZERO (&sets[i]);
      FD_SET (fd, &sets[i]);
    }
  CHECK (select (fd + 1, &sets[0], &sets[1], &sets[2], &none)
	 == !!(events & POLLIN) + !!(events & POLLOUT) + !!(events & POLLPRI));
  CHECK (!FD_ISSET (fd, &sets[0]) == !(events & POLLIN));
  CHECK (!FD_ISSET (fd, &sets[1]) == !(events & POLLOUT));
  CHECK (!FD_ISSET (fd, &sets[2]) == !(events & POLLPRI));
}

TEST (events, 30, "poll() and select() tell what is ready")
{
  int listener = new_listener (1), pair[2] = { new_socket (SOCK_STREAM) };
  char c;

  check_events (listener, 0);
  CHECK (connect_to_server (pair[0]) == 0);
  check_events (listener, POLLIN);
  CHECK ((pair[1] = accept (listener, NULL, NULL)) >= 0);
  check_events (listener, 0);
  for (int i = 0; i < 2; i++)
    {
      check_events (pair[i], POLLOUT);
      CHECK (send_byte (pair[!i]) == 1);
      check_events (pair[i], POLLIN | POLLOUT);
      CHECK (receive_byte (pair[i]) == 1);
      check_events (pair[i], POLLOUT);
    }
  CHECK (send (pair[1], "x", 1, MSG_OOB) == 1);
  check_events (pair[0], POLLOUT | POLLPRI);
  CHECK (recv (pair[0], &c, 1, MSG_OOB) == 1);
  check_events (pair[0], POLLOUT);
  CHECK (shutdown (pair[1], SHUT_WR) == 0);
  check_events (pair[0], POLLIN | POLLOUT);
  CHECK (receive_byte (pair[0]) == 0);
  check_events (pair[0], POLLIN | POLLOUT);
  close (pair[1]);
  check_events (pair[0], POLLIN | POLLOUT);
}

TEST (reset, 30, "poll() and recv() notice that the peer has reset it")
{
  int pair[2];
  char c;
  connect_pair (pair, 0);
  reset (pair[1]);
  CHECK (poll_one (pair[0], POLLIN | POLLOUT, SOON) & POLLIN);
  /* Cygwin says ECONNABORTED at first. */
  CHECK (recv (pair[0], &c, 1, 0) == -1
	 && (errno == ECONNRESET || errno == ECONNABORTED));
  CHECK (poll_one (pair[0], POLLIN | POLLOUT, SOON) & POLLIN);
}

TEST (many, 30, "poll() can wait for more sockets than Windows can")
{
  enum { COUNT = 150 };	/* WaitForMultipleObjects() takes 64. */
  struct pollfd p[COUNT];
  struct sockaddr_in addresses[COUNT];
  int sender = new_socket (SOCK_DGRAM);

  for (int i = 0; i < COUNT; i++)
    {
      p[i] = (struct pollfd) { new_server (SOCK_DGRAM), POLLIN, 0 };
      addresses[i] = server;
    }
  CHECK (poll (p, COUNT, 0) == 0);
  for (int i = COUNT - 1; i >= 0; i -= 20)
    {
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  sleep_ms (50);
	  CHECK (sendto (sender, "x", 1, 0, (struct sockaddr *) &addresses[i],
			 sizeof *addresses) == 1);
	  _exit (0);
	}
      CHECK (poll (p, COUNT, SOON) == 1);
      CHECK (p[i].revents == POLLIN);
      CHECK (receive_byte (p[i].fd) == 1);
      CHECK (succeeds (pid));
    }
}

TEST (twice, 30, "poll() can wait for the same socket twice")
{
  int pair[2];
  connect_pair (pair, 0);
  struct pollfd p[] = { { pair[0], POLLIN, 0 }, { dup (pair[0]), POLLIN, 0 },
			{ pair[0], POLLOUT, 0 } };
  CHECK (poll (p, 2, 50) == 0);
  CHECK (poll (p, 3, 50) == 1 && p[2].revents == POLLOUT);
  CHECK (send_byte (pair[1]) == 1);
  CHECK (poll (p, 2, SOON) == 2);
  CHECK (p[0].revents == POLLIN && p[1].revents == POLLIN);
}

/* ---- SO_LINGER ---- */

FIX (linger, 20, "close() waits only as long as SO_LINGER says")
{
  int pair[2];
  size_t sent = fill_pair (pair, 1);
  double begin = now ();
  CHECK (close (pair[0]) == 0);
  CHECK (now () - begin >= 900);
  /* The other side still gets everything. */
  CHECK (drain (pair[1]) == sent);
}

static void *
drain_late (void *fd)
{
  sleep_ms (200);
  return (void *) drain (*(int *) fd);
}

TEST (linger_until_read, 30, "a lingering close() ends when all was received")
{
  int pair[2];
  void *received;
  size_t sent = fill_pair (pair, 60);
  pthread_t reader = start_thread (drain_late, &pair[1]);
  double begin = now ();
  CHECK (close (pair[0]) == 0);
  CHECK (now () - begin > 100);
  CHECK (pthread_join (reader, &received) == 0);
  CHECK ((size_t) received == sent);
}

FIX (linger_signal, 30, "a signal ends a lingering close(), but it's closed")
{
  int pair[2];
  size_t sent = fill_pair (pair, 60);
  set_alarm (count_signal, 0, 200, 200);
  double begin = now ();
  CHECK (close (pair[0]) == 0);
  CHECK (now () - begin > 100);
  stop_alarm ();
  CHECK (FAILS (fcntl (pair[0], F_GETFD), EBADF));
  CHECK (drain (pair[1]) == sent);
}

FIX (linger_exit, 20, "a program that exits doesn't linger")
{
  int listener = new_listener (1);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      struct linger linger = { 1, 60 };
      int fd = new_socket (SOCK_STREAM);
      close (listener);
      set_option (fd, SO_LINGER, &linger, sizeof linger);
      CHECK (connect_to_server (fd) == 0);
      fill (fd);
      exit (0);
    }
  int fd = accept (listener, NULL, NULL);
  CHECK (succeeds (pid));
  CHECK (drain (fd) > 0);
}

FIX (linger_dup, 20, "a duplicate works after a lingering close()")
{
  int pair[2];
  char c;
  size_t sent = fill_pair (pair, 1);
  int copy = dup (pair[0]);
  CHECK (copy >= 0);
  /* Linux returns at once, but Winsock has no way to do that. */
  CHECK (close (pair[0]) == 0);
  for (size_t bytes = 0; bytes < sent; bytes++)
    {
      CHECK (recv (pair[1], &c, 1, 0) == 1);
    }
  pair[0] = copy;
  check_connected (pair);
}

#ifdef __CYGWIN__
/* Linux lingers then, but Cygwin would have to lock the table of descriptors
   meanwhile. */
FIX (linger_dup2, 20, "dup2() doesn't linger")
{
  int pair[2], null = open ("/dev/null", O_RDONLY);
  size_t sent = fill_pair (pair, 60);
  CHECK (dup2 (null, pair[0]) == pair[0]);
  CHECK (drain (pair[1]) == sent);
}
#endif

/* ---- exec(), and handles ---- */

TEST (exec, 30, "a program that is started with exec() can use a socket")
{
  int pair[2];
  char data[10];
  connect_pair (pair, 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (dup2 (pair[0], 0) == 0 && dup2 (pair[0], 1) == 1);
      execlp ("sh", "sh", "-c", "read a && echo got $a", NULL);
      _exit (FAILED);
    }
  CHECK (send (pair[1], "x\n", 2, 0) == 2);
  CHECK (succeeds (pid));
  CHECK (recv (pair[1], data, sizeof data, 0) == 6);
  CHECK (memcmp (data, "got x\n", 6) == 0);
  check_connected (pair);
}

TEST (exec_closes, 30, "exec() closes a socket with SOCK_CLOEXEC")
{
  int listener = new_listener (1);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      int fd = socket (AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
      CHECK (connect_to_server (fd) == 0);
      execlp ("sh", "sh", "-c", "read wait", NULL);
      _exit (FAILED);
    }
  CHECK (drain (accept (listener, NULL, NULL)) == 0);
}

static void
use_sockets (void)
{
  struct sockaddr_in address;
  socklen_t size = sizeof address;
  int pair[2];

  connect_pair (pair, 0);
  check_connected (pair);
  int copy = dup (pair[0]);
  check_events (pair[0], POLLOUT);
  close (copy);
  close (pair[0]);
  close (pair[1]);

  int listener = new_listener (1), client = new_socket (SOCK_STREAM);
  CHECK (connect_to_server (client) == 0);
  CHECK (FAILS (accept (listener, invalid, &size), EFAULT));
  CHECK (FAILS (connect_to_server (client), EISCONN));
  close (client);
  close (listener);
}

FIX (handles, 30, "sockets don't leave handles open")
{
  repeat (use_sockets);
}
