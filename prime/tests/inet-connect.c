/* inet-connect.c: how TCP sockets get their connections */

#include "socket.h"
#include <sys/param.h>

/* The sockets of the test, for its threads */
static int shared[2];

static void
greet_and_close (int fd)
{
  CHECK (send_byte (fd) == 1);
  close (fd);
}

/* Send a byte to each client, until the test ends. */
static void *
greet_clients (void *listener)
{
  int fd;
  while ((fd = accept (*(int *) listener, NULL, NULL)) >= 0)
    {
      greet_and_close (fd);
    }
  return NULL;
}

/* ---- connect() ---- */

TEST (connect_states, 30, "a nonblocking connect() tells how it is going")
{
  int listener = new_listener (0), queued = fill_queue ();
  int fd = new_socket (SOCK_STREAM);

  CHECK (writable (fd, 0));
  set_nonblocking (fd, true);
  CHECK (FAILS (connect_to_server (fd), EINPROGRESS));
  CHECK (FAILS (connect_to_server (fd), EALREADY));
  CHECK (poll_one (fd, POLLIN | POLLOUT, 0) == 0);
  CHECK (FAILS (connect_to_server (fd), EALREADY));
  int pair[2] = { fd, accept_all (listener, queued + 1) };
  CHECK (poll_one (fd, POLLIN | POLLOUT, SOON) == POLLOUT);
  check_is_connected (fd);
  check_connected (pair);
}

TEST (connect_refused, 30, "connect() can fail, and then succeed")
{
  int listener = new_server (SOCK_STREAM);
  int pair[2] = { new_socket (SOCK_STREAM) };
  CHECK (FAILS (connect_to_server (pair[0]), ECONNREFUSED));
  CHECK (FAILS (connect_to_server (pair[0]), ECONNREFUSED));
  CHECK (listen (listener, 1) == 0);
  CHECK (connect_to_server (pair[0]) == 0);
  CHECK ((pair[1] = accept (listener, NULL, NULL)) >= 0);
  check_connected (pair);
}

/* Begin to connect a nonblocking socket.  If that has failed before, Linux
   first reports that once more. */
static void
begin_to_connect (int fd)
{
  CHECK (FAILS (connect_to_server (fd), EINPROGRESS)
	 || (errno == ECONNABORTED
	     && FAILS (connect_to_server (fd), EINPROGRESS)));
}

FIX (connect_again, 30, "a nonblocking connect() can fail, and then succeed")
{
  int listener = new_server (SOCK_STREAM);
  int pair[2] = { new_socket (SOCK_STREAM) };

  set_nonblocking (pair[0], true);
  for (int i = 0; i < 2; i++)
    {
      begin_to_connect (pair[0]);
      CHECK (writable (pair[0], SOON));
      CHECK (socket_error (pair[0]) == ECONNREFUSED);
    }
  CHECK (listen (listener, 1) == 0);
  begin_to_connect (pair[0]);
  CHECK (writable (pair[0], SOON));
  check_is_connected (pair[0]);
  CHECK ((pair[1] = accept (listener, NULL, NULL)) >= 0);
  check_connected (pair);
}

FIX (connect_interrupted, 30, "connect() goes on after a signal")
{
  int listener = new_listener (0), queued = fill_queue ();
  int pair[2] = { new_socket (SOCK_STREAM) };

  set_alarm (count_signal, 0, 100, 100);
  CHECK (FAILS (connect_to_server (pair[0]), EINTR));
  CHECK (FAILS (connect_to_server (pair[0]), EINTR));
  stop_alarm ();
  CHECK (poll_one (pair[0], POLLOUT, 0) == 0);
  pair[1] = accept_all (listener, queued + 1);
  CHECK (connect_to_server (pair[0]) == 0);
  CHECK (FAILS (connect_to_server (pair[0]), EISCONN));
  check_connected (pair);
}

FIX (connect_interrupted_poll, 30, "after a signal, poll() waits for connect()")
{
  int listener = new_listener (0), queued = fill_queue ();
  int pair[2] = { new_socket (SOCK_STREAM) };

  set_alarm (count_signal, 0, 100, 100);
  CHECK (FAILS (connect_to_server (pair[0]), EINTR));
  stop_alarm ();
  CHECK (poll_one (pair[0], POLLIN | POLLOUT, 0) == 0);
  pair[1] = accept_all (listener, queued + 1);
  CHECK (poll_one (pair[0], POLLIN | POLLOUT, SOON) == POLLOUT);
  check_is_connected (pair[0]);
  check_connected (pair);
}

/* What accept_late() accepts */
static struct
{
  int listener, queued, fd;	/* See fill_queue(). */
} late;

/* Let the client connect after a few signals. */
static void
accept_late (int number UNUSED)
{
  if (++signals == 3)
    {
      late.fd = accept_all (late.listener, late.queued + 1);
    }
}

TEST (connect_restarted, 30, "SA_RESTART lets connect() go on")
{
  late.listener = new_listener (0);
  late.queued = fill_queue ();
  set_alarm (accept_late, SA_RESTART, 100, 100);
  CHECK (connect_to_server (new_socket (SOCK_STREAM)) == 0);
  CHECK (signals >= 3);
}

FIX (connect_send, 30, "send() waits until a nonblocking connect() is done")
{
  int pair[2] = { new_socket (SOCK_STREAM) };
  late.listener = new_listener (0);
  late.queued = fill_queue ();
  set_nonblocking (pair[0], true);
  CHECK (FAILS (connect_to_server (pair[0]), EINPROGRESS));
  CHECK (FAILS (send_byte (pair[0]), EAGAIN));
  CHECK (FAILS (receive_byte (pair[0]), EAGAIN));
  set_nonblocking (pair[0], false);
  set_alarm (accept_late, SA_RESTART, 100, 100);
  CHECK (send_byte (pair[0]) == 1);
  CHECK (signals >= 3);
  stop_alarm ();
  pair[1] = late.fd;
  CHECK (receive_byte (pair[1]) == 1);
  check_connected (pair);
}

FIX (connect_send_refused, 30, "send() and recv() fail if connect() fails")
{
  signal (SIGPIPE, SIG_IGN);
  new_server (SOCK_STREAM);
  for (int i = 0; i < 2; i++)
    {
      int fd = new_socket (SOCK_STREAM);
      set_nonblocking (fd, true);
      CHECK (FAILS (connect_to_server (fd), EINPROGRESS));
      set_nonblocking (fd, false);
      CHECK ((i ? receive_byte (fd) : send_byte (fd)) == -1);
      /* Cygwin says ENOTCONN. */
      CHECK (errno == ECONNREFUSED || errno == ENOTCONN);
    }
}

TEST (connect_listener, 30, "a listener still accepts after connect()")
{
  int other = new_listener (1);
  struct sockaddr_in address = server;
  int listener = new_listener (1), pair[2] = { new_socket (SOCK_STREAM) };
  CHECK (FAILS (connect (listener, (struct sockaddr *) &address,
			 sizeof address), EISCONN));
  CHECK (connect_to_server (pair[0]) == 0);
  CHECK ((pair[1] = accept (listener, NULL, NULL)) >= 0);
  check_connected (pair);
  close (other);
}

TEST (connect_async, 30, "connect() doesn't call a socket with FIOASYNC ready")
{
  int on = 1, listener = new_listener (0), queued = fill_queue ();
  int fd = new_socket (SOCK_STREAM);

  signal (SIGIO, count_signal);
  set_nonblocking (fd, true);
  CHECK (ioctl (fd, FIOASYNC, &on) == 0);
  CHECK (FAILS (connect_to_server (fd), EINPROGRESS));
  CHECK (FAILS (connect_to_server (fd), EALREADY));
  accept_all (listener, queued + 1);
  while (connect_to_server (fd) != 0 && errno != EISCONN)
    {
      CHECK (errno == EALREADY);
      sleep_ms (10);
    }
}

RARE (connect_dup, 30, "a duplicate of a socket is connected, too")
{
  int listener = new_listener (1), fd = new_socket (SOCK_STREAM);
  int pair[2] = { dup (fd) };
  CHECK (connect_to_server (fd) == 0);
  CHECK ((pair[1] = accept (listener, NULL, NULL)) >= 0);
  CHECK (poll_one (pair[0], POLLIN | POLLOUT, SOON) == POLLOUT);
  check_connected (pair);
  CHECK (FAILS (connect_to_server (pair[0]), EISCONN));
  CHECK (close (fd) == 0);
  check_connected (pair);
}

/* Bash does this for /dev/tcp.  Winsock then often doesn't know that the
   duplicate is connected. */
FIX (dup_shutdown, 30, "shutdown() and getpeername() work with a duplicate")
{
  for (int i = 0; i < 100; i++)
    {
      int listener = new_listener (1), fd = new_socket (SOCK_STREAM), pair[2];
      struct sockaddr_in peer;
      socklen_t size = sizeof peer;
      bool before = i % 2;

      if (before)
	{
	  pair[0] = dup (fd);
	}
      CHECK (connect_to_server (fd) == 0);
      if (!before)
	{
	  pair[0] = dup (fd);
	}
      CHECK (pair[0] >= 0 && close (fd) == 0);
      CHECK ((pair[1] = accept (listener, NULL, NULL)) >= 0);
      if (i % 4 < 2)	/* shutdown() has to work without this, too. */
	{
	  CHECK (getpeername (pair[0], (struct sockaddr *) &peer, &size) == 0);
	  CHECK (peer.sin_port == server.sin_port);
	}
      CHECK (shutdown (pair[0], SHUT_WR) == 0);
      CHECK (readable (pair[1], SOON));
      CHECK (receive_byte (pair[1]) == 0);
      close (pair[0]);
      close (pair[1]);
      close (listener);
    }
}

/* Most calls for a socket that was just connected would let Winsock wait for
   the next tick of the system timer, up to 16 ms. */
TEST (connect_fast, 30, "connect() doesn't wait for the system timer")
{
  int listener = new_listener (1), slow = 0;
  for (int i = 0; i < 40; i++)
    {
      int fd = new_socket (SOCK_STREAM);
      double start = now ();
      CHECK (connect_to_server (fd) == 0);
      slow += now () - start > 5;
      close (accept (listener, NULL, NULL));
      close (fd);
    }
  CHECK (slow < 20);
}

/* Winsock itself tells the kernel a bit later that the socket is connected. */
RARE (dup_nonblocking, 30, "duplicates are connected as soon as poll() returns")
{
  int listener = new_listener (1);
  for (int i = 0; i < 200; i++)
    {
      int fd = new_socket (SOCK_STREAM), copy = dup (fd);
      struct sockaddr_in peer;
      socklen_t size = sizeof peer;
      set_nonblocking (fd, true);
      begin_to_connect (fd);
      int accepted = accept (listener, NULL, NULL);
      CHECK (writable (fd, SOON));
      CHECK (getpeername (copy, (struct sockaddr *) &peer, &size) == 0);
      CHECK (peer.sin_port == server.sin_port);
      close (fd);
      close (copy);
      close (accepted);
    }
}

FIX (dup_linger, 30, "getpeername() doesn't reset the connection")
{
  int listener = new_listener (1), fd = new_socket (SOCK_STREAM), pair[2];
  struct sockaddr_in peer;
  socklen_t size = sizeof peer;
  struct linger reset = { 1, 0 };

  CHECK (setsockopt (fd, SOL_SOCKET, SO_LINGER, &reset, sizeof reset) == 0);
  CHECK ((pair[0] = dup (fd)) >= 0);
  /* From now on, Winsock remembers that this one isn't connected. */
  CHECK (FAILS (getpeername (pair[0], (struct sockaddr *) &peer, &size),
		ENOTCONN));
  CHECK (connect_to_server (fd) == 0);
  CHECK ((pair[1] = accept (listener, NULL, NULL)) >= 0);
  CHECK (getpeername (pair[0], (struct sockaddr *) &peer, &size) == 0);
  check_connected (pair);
  /* It still resets the connection in the end. */
  CHECK (close (fd) == 0 && close (pair[0]) == 0);
  CHECK (readable (pair[1], SOON));
  CHECK (FAILS (receive_byte (pair[1]), ECONNRESET));
}

/* ---- connect() while others look at the same socket ---- */

/* What the server of check_seen() does */
static struct
{
  int listener, queued;		/* See fill_queue(). */
  void (*serve) (int);		/* What it does with the connection, or NULL */
  bool done;
} seen;

/* Let the server accept the connection of shared[0], if there is one.  Then
   poll() is the first to notice that connect() has succeeded or failed, but
   connect() is the first to notice what the server does after that. */
static void
see_first (int number UNUSED)
{
  if (seen.done || writable (shared[0], 0))
    {
      return;			/* connect() hasn't begun yet, or goes on. */
    }
  int fd = seen.serve ? accept_all (seen.listener, seen.queued + 1) : -1;
  CHECK (writable (shared[0], SOON));
  if (seen.serve)
    {
      seen.serve (fd);
      sleep_ms (100);		/* until that arrives */
    }
  seen.done = true;
}

/* Check that connect() knows how it has ended if a signal handler, instead of
   another thread, has seen that first.  This way, it does so every time. */
static void
check_seen (void (*serve) (int), int error)
{
  shared[0] = new_socket (SOCK_STREAM);
  if (serve)
    {
      seen.listener = new_listener (0);
      seen.queued = fill_queue ();
      seen.serve = serve;
    }
  else
    {
      new_server (SOCK_STREAM);
    }
  set_alarm (see_first, SA_RESTART, 100, 100);
  CHECK (connect_to_server (shared[0]) == (error ? -1 : 0));
  CHECK (!error || errno == error);
  CHECK (!serve || seen.done);
  stop_alarm ();
}

static void
keep_open (int fd)
{
  shared[1] = fd;
}

FIX (connect_seen, 20, "connect() works if others see that first")
{
  check_seen (keep_open, 0);
  check_connected (shared);
}

FIX (connect_seen_refused, 30, "connect() fails if others see that first")
{
  check_seen (NULL, ECONNREFUSED);
}

FIX (connect_seen_closed, 30, "connect() works if the server closes at once")
{
  check_seen (greet_and_close, 0);
  CHECK (drain (shared[0]) == 1);
}

#ifdef __CYGWIN__
/* Linux tells about the reset here. */
FIX (connect_seen_reset, 30, "connect() works if the server resets at once")
{
  check_seen (reset, 0);
}
#endif

static void *
keep_polling (void *unused UNUSED)
{
  for (;;)
    {
      writable (shared[0], 0);
    }
  return NULL;
}

TEST (connect_polled, 30, "connect() works while other threads poll the socket")
{
  int listener = new_listener (1);
  start_thread (greet_clients, &listener);
  shared[0] = new_socket (SOCK_STREAM);
  for (int i = 0; i < 3; i++)
    {
      start_thread (keep_polling, NULL);
    }
  for (int i = 0; i < 100; i++)
    {
      int fd = new_socket (SOCK_STREAM);
      CHECK (dup2 (fd, shared[0]) == shared[0]);
      close (fd);
      CHECK (connect_to_server (shared[0]) == 0);
      CHECK (drain (shared[0]) == 1);
    }
}

/* ---- A child connects a socket of its parent ---- */

/* Check that the parent can use a socket that a child has connected. */
static void
check_shared (void)
{
  CHECK (poll_one (shared[0], POLLIN | POLLOUT, SOON) == POLLOUT);
  check_connected (shared);
  check_is_connected (shared[0]);
  check_connected (shared);
}

static void
connect_shared (void *unused UNUSED)
{
  CHECK (connect_to_server (shared[0]) == 0);
}

FIX (child_connects, 30, "a child can connect a socket of its parent")
{
  int listener = new_listener (1);
  shared[0] = new_socket (SOCK_STREAM);
  CHECK (succeeds (start_child (connect_shared, NULL)));
  CHECK ((shared[1] = accept (listener, NULL, NULL)) >= 0);
  check_shared ();
}

FIX (child_shutdown, 30, "a parent can shut down what its child connected")
{
  int listener = new_listener (1);
  struct sockaddr_in peer;
  socklen_t size = sizeof peer;
  shared[0] = new_socket (SOCK_STREAM);
  CHECK (succeeds (start_child (connect_shared, NULL)));
  CHECK ((shared[1] = accept (listener, NULL, NULL)) >= 0);
  CHECK (getpeername (shared[0], (struct sockaddr *) &peer, &size) == 0);
  CHECK (peer.sin_port == server.sin_port);
  CHECK (shutdown (shared[0], SHUT_WR) == 0);
  CHECK (readable (shared[1], SOON) && receive_byte (shared[1]) == 0);
}

static void
fail_to_connect (void *unused UNUSED)
{
  CHECK (FAILS (connect_to_server (shared[0]), ECONNREFUSED));
}

FIX (child_refused, 30, "a parent knows that its child couldn't connect")
{
  char c;
  int listener = new_server (SOCK_STREAM);
  shared[0] = new_socket (SOCK_STREAM);
  CHECK (succeeds (start_child (fail_to_connect, NULL)));
  CHECK (FAILS (recv (shared[0], &c, 1, 0), ENOTCONN));
  /* Another child can try again. */
  CHECK (listen (listener, 1) == 0);
  CHECK (succeeds (start_child (connect_shared, NULL)));
  CHECK ((shared[1] = accept (listener, NULL, NULL)) >= 0);
  check_shared ();
}

/* A child tells its parent here that it's connecting. */
static int connecting[2];

/* Let the server accept what is in its queue once a child is connecting, and
   check that the connection works. */
static void
accept_child (int listener, int queued, pid_t pid)
{
  char c;
  close (connecting[1]);
  CHECK (read (connecting[0], &c, 1) == 1);
  CHECK (poll_one (shared[0], POLLOUT, 0) == 0);
  shared[1] = accept_all (listener, queued + 1);
  CHECK (succeeds (pid));
  check_shared ();
}

/* Windows gives up if the child ends too early. */
static void
connect_nonblocking (void *unused UNUSED)
{
  CHECK (FAILS (connect_to_server (shared[0]), EINPROGRESS));
  CHECK (write (connecting[1], "x", 1) == 1);
  CHECK (writable (shared[0], SOON));
}

FIX (child_nonblocking, 30, "a nonblocking connect() in a child doesn't wait")
{
  int listener = new_listener (0), queued = fill_queue ();
  CHECK (pipe (connecting) == 0);
  shared[0] = new_socket (SOCK_STREAM);
  set_nonblocking (shared[0], true);
  accept_child (listener, queued, start_child (connect_nonblocking, NULL));
}

static void
connect_with_signals (void *unused UNUSED)
{
  set_alarm (count_signal, 0, 100, 100);
  CHECK (FAILS (connect_to_server (shared[0]), EINTR));
  stop_alarm ();
  CHECK (write (connecting[1], "x", 1) == 1);
  CHECK (connect_to_server (shared[0]) == 0);
}

FIX (child_interrupted, 30, "a signal interrupts connect() in a child")
{
  int listener = new_listener (0), queued = fill_queue ();
  CHECK (pipe (connecting) == 0);
  shared[0] = new_socket (SOCK_STREAM);
  accept_child (listener, queued, start_child (connect_with_signals, NULL));
}

/* Wait until the time start, then call connect(). */
static void
connect_at (void *start)
{
  spin_ms (*(double *) start - now ());
  CHECK (connect_to_server (shared[0]) == 0 || errno == EISCONN);
}

RARE (connect_twice, 30, "two processes can connect a socket at the same time")
{
  int listener = new_listener (1);
  for (int i = 0; i < 20; i++)
    {
      double start = now () + 20;
      shared[0] = new_socket (SOCK_STREAM);
      pid_t pid = start_child (connect_at, &start);
      connect_at (&start);
      CHECK ((shared[1] = accept (listener, NULL, NULL)) >= 0);
      CHECK (succeeds (pid));
      check_shared ();
      close (shared[0]);
      close (shared[1]);
    }
}

/* ---- accept() ---- */

FIX (accept4_flags, 30, "accept4() gives the new socket its flags")
{
  for (int i = 0; i < 16; i++)
    {
      int listener = new_listener (1), client = new_socket (SOCK_STREAM);
      CHECK (fcntl (listener, F_SETFD, i & 1 ? FD_CLOEXEC : 0) == 0);
      set_nonblocking (listener, i & 2);
      CHECK (connect_to_server (client) == 0);
      CHECK (readable (listener, SOON));
      int fd = accept4 (listener, NULL, NULL, (i & 4 ? SOCK_CLOEXEC : 0)
					      | (i & 8 ? SOCK_NONBLOCK : 0));
      CHECK (fd >= 0);
      CHECK (fcntl (fd, F_GETFD) == (i & 4 ? FD_CLOEXEC : 0));
      CHECK (!(fcntl (fd, F_GETFL) & O_NONBLOCK) == !(i & 8));
      close (fd);
      close (client);
      close (listener);
    }
}

FIX (accept_flags, 30, "accept() doesn't pass on FD_CLOEXEC")
{
  int listener = new_listener (1);
  CHECK (fcntl (listener, F_SETFD, FD_CLOEXEC) == 0);
  set_nonblocking (listener, true);
  CHECK (connect_to_server (new_socket (SOCK_STREAM)) == 0);
  CHECK (readable (listener, SOON));
  int fd = accept (listener, NULL, NULL);
  CHECK (fd >= 0);
  CHECK (fcntl (fd, F_GETFD) == 0);
#ifdef __CYGWIN__
  /* It has always passed on this one, unlike Linux. */
  CHECK (fcntl (fd, F_GETFL) & O_NONBLOCK);
#else
  CHECK (!(fcntl (fd, F_GETFL) & O_NONBLOCK));
#endif
}

FIX (accept_invalid, 30, "accept() closes the new socket if a pointer is bad")
{
  struct sockaddr_in address;
  int listener = new_listener (1), pair[2];
  char c;

  for (int i = 0; i < 2; i++)
    {
      socklen_t size = sizeof address;
      int client = new_socket (SOCK_STREAM), next = dup (client);
      CHECK (close (next) == 0);
      CHECK (connect_to_server (client) == 0);
      CHECK (FAILS (i ? accept (listener, (struct sockaddr *) &address, invalid)
			: accept4 (listener, invalid, &size, 0), EFAULT));
      check_not_locked ();
      CHECK (dup (0) == next && close (next) == 0);
      CHECK (readable (client, SOON));
      CHECK (recv (client, &c, 1, 0) == 0);
      close (client);
    }
  pair[0] = new_socket (SOCK_STREAM);
  CHECK (connect_to_server (pair[0]) == 0);
  CHECK ((pair[1] = accept (listener, NULL, NULL)) >= 0);
  check_connected (pair);
}

TEST (accept_address, 30, "accept() returns the address of the client")
{
  int listener = new_listener (1);
  for (int space = 0; space <= 20; space += 4)
    {
      struct sockaddr_in name, all[2];
      socklen_t size = sizeof name;
      int copied = MIN (space, 16);
      int client = new_socket (SOCK_STREAM);
      CHECK (connect_to_server (client) == 0);
      CHECK (getsockname (client, (struct sockaddr *) &name, &size) == 0);
      memset (all, 0x55, sizeof all);
      size = space;
      int fd = accept (listener, (struct sockaddr *) all, &size);
      CHECK (fd >= 0);
      CHECK (size == sizeof name);
      CHECK (memcmp (all, &name, copied) == 0);
      CHECK (((char *) all)[copied] == 0x55);
      close (client);
      close (fd);
    }
}

TEST (accept_nonblocking, 30, "accept() fails with EAGAIN without a client")
{
  int listener = new_listener (2);
  set_nonblocking (listener, true);
  CHECK (FAILS (accept (listener, NULL, NULL), EAGAIN));
  CHECK (!readable (listener, 0));
  CHECK (connect_to_server (new_socket (SOCK_STREAM)) == 0);
  CHECK (connect_to_server (new_socket (SOCK_STREAM)) == 0);
  for (int i = 0; i < 2; i++)
    {
      CHECK (readable (listener, SOON));
      CHECK (accept (listener, NULL, NULL) >= 0);
    }
  CHECK (!readable (listener, 0));
  CHECK (FAILS (accept (listener, NULL, NULL), EAGAIN));
  CHECK (FAILS (accept (new_socket (SOCK_STREAM), NULL, NULL), EINVAL));
  CHECK (FAILS (accept4 (listener, NULL, NULL, 1), EINVAL));
}

TEST (ipv6, 30, "TCP works with IPv6")
{
  struct sockaddr_in6 address = { .sin6_family = AF_INET6 }, name;
  struct sockaddr *a = (struct sockaddr *) &address;
  socklen_t size = sizeof address;
  int listener = socket (AF_INET6, SOCK_STREAM, 0);
  int pair[2] = { socket (AF_INET6, SOCK_STREAM, 0) };

  address.sin6_addr = in6addr_loopback;
  if (listener < 0 || (bind (listener, a, size) != 0 && errno == EADDRNOTAVAIL))
    {
      SKIP ("There is no IPv6.");
    }
  CHECK (listen (listener, 1) == 0);
  CHECK (getsockname (listener, a, &size) == 0);
  CHECK (connect (pair[0], a, size) == 0);
  CHECK ((pair[1] = accept (listener, (struct sockaddr *) &name, &size)) >= 0);
  CHECK (size == sizeof name && name.sin6_family == AF_INET6);
  CHECK (IN6_IS_ADDR_LOOPBACK (&name.sin6_addr));
  check_connected (pair);
}

static void
greet_in_child (void *listener)
{
  greet_clients (listener);
}

/* Check that each client gets a byte. */
static void
check_greeting (int count)
{
  int clients[8];
  for (int i = 0; i < count; i += 8)
    {
      for (int j = 0; j < 8; j++)
	{
	  clients[j] = new_socket (SOCK_STREAM);
	  CHECK (connect_to_server (clients[j]) == 0);
	}
      for (int j = 0; j < 8; j++)
	{
	  CHECK (readable (clients[j], SOON));
	  CHECK (drain (clients[j]) == 1);
	  close (clients[j]);
	}
    }
}

RARE (accept_threads, 30, "several threads can accept connections")
{
  int listener = new_listener (8);
  for (int i = 0; i < 4; i++)
    {
      start_thread (greet_clients, &listener);
    }
  check_greeting (80);
}

RARE (accept_processes, 30, "several processes can accept connections")
{
  int listener = new_listener (8);
  for (int i = 0; i < 4; i++)
    {
      start_child (greet_in_child, &listener);
    }
  check_greeting (80);
}
