/* socket.h: what the tests of sockets share */

#include "test.h"
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <netinet/udp.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/uio.h>

#ifndef UDP_SEGMENT
#define UDP_SEGMENT 2	/* Older headers of Cygwin don't have it. */
#endif

/* How many milliseconds something may take that usually happens at once.  A
   busy machine can stand still for seconds. */
#define SOON 10000

/* Whether a call fails with this errno */
#define FAILS(call, error) ((call) == -1 && errno == (error))

/* Where connect_to_server() connects to: the last socket that new_server()
   made */
static struct sockaddr_in server;

static inline int
new_socket (int type)
{
  int fd = socket (AF_INET, type, 0);
  CHECK (fd >= 0);
  return fd;
}

static inline void
set_option (int fd, int option, const void *value, socklen_t size)
{
  CHECK (setsockopt (fd, SOL_SOCKET, option, value, size) == 0);
}

/* Make a socket with an unused port of 127.0.0.1.  A TCP socket refuses
   connections until somebody calls listen(). */
static inline int
new_server (int type)
{
  socklen_t size = sizeof server;
  int fd = new_socket (type);
  server = (struct sockaddr_in) { .sin_family = AF_INET };
  server.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  CHECK (bind (fd, (struct sockaddr *) &server, size) == 0);
  CHECK (getsockname (fd, (struct sockaddr *) &server, &size) == 0);
  return fd;
}

/* backlog: how many clients can connect before the first accept() */
static inline int
new_listener (int backlog)
{
  int fd = new_server (SOCK_STREAM);
  CHECK (listen (fd, backlog) == 0);
  return fd;
}

static inline int
connect_to_server (int fd)
{
  return connect (fd, (struct sockaddr *) &server, sizeof server);
}

/* Connect two TCP sockets.  pair[0] is the client.
   buffer: the size of their buffers, or 0 for the default */
static inline void
connect_pair (int pair[2], int buffer)
{
  int listener = new_server (SOCK_STREAM);
  pair[0] = new_socket (SOCK_STREAM);
  if (buffer)
    {
      set_option (listener, SO_RCVBUF, &buffer, sizeof buffer);
      set_option (pair[0], SO_RCVBUF, &buffer, sizeof buffer);
      set_option (pair[0], SO_SNDBUF, &buffer, sizeof buffer);
    }
  CHECK (listen (listener, 1) == 0);
  CHECK (connect_to_server (pair[0]) == 0);
  CHECK ((pair[1] = accept (listener, NULL, NULL)) >= 0);
  if (buffer)
    {
      set_option (pair[1], SO_SNDBUF, &buffer, sizeof buffer);
    }
  close (listener);
}

/* Send data to the server in datagrams of up to 100 bytes, with one call. */
static inline ssize_t
send_segments (int fd, void *data, size_t size)
{
  char control[CMSG_SPACE (sizeof (uint16_t))] = "";
  struct iovec buffer = { data, size };
  struct msghdr message = { &server, sizeof server, &buffer, 1,
			    control, sizeof control, 0 };
  struct cmsghdr *c = CMSG_FIRSTHDR (&message);
  c->cmsg_level = SOL_UDP;
  c->cmsg_type = UDP_SEGMENT;
  c->cmsg_len = CMSG_LEN (sizeof (uint16_t));
  *(uint16_t *) CMSG_DATA (c) = 100;
  return sendmsg (fd, &message, 0);
}

static inline ssize_t
receive_byte (int fd)
{
  char c;
  return recv (fd, &c, 1, 0);
}

static inline ssize_t
send_byte (int fd)
{
  return send (fd, "x", 1, 0);
}

/* Return and reset the error of a socket. */
static inline int
socket_error (int fd)
{
  int error;
  socklen_t size = sizeof error;
  CHECK (getsockopt (fd, SOL_SOCKET, SO_ERROR, &error, &size) == 0);
  return error;
}

/* Close a socket so that the other side gets a reset. */
static inline void
reset (int fd)
{
  struct linger linger = { 1, 0 };
  set_option (fd, SO_LINGER, &linger, sizeof linger);
  CHECK (close (fd) == 0);
}

/* Send to a socket until it's full.  Return how many bytes it took. */
static inline size_t
fill (int fd)
{
  static char data[65536];
  size_t bytes = 0;
  do
    {
      ssize_t n;
      while ((n = send (fd, data, sizeof data, MSG_DONTWAIT)) > 0)
	{
	  bytes += n;
	}
      CHECK (errno == EAGAIN);
    }
  while (writable (fd, 50));	/* The kernel might still move some data. */
  return bytes;
}

/* Receive everything until the other side closes the connection.  Return how
   many bytes that was. */
static inline size_t
drain (int fd)
{
  static char data[65536];
  size_t bytes = 0;
  ssize_t n;
  while ((n = recv (fd, data, sizeof data, 0)) > 0)
    {
      bytes += n;
    }
  CHECK (n == 0);
  return bytes;
}

static inline void *
open_file (void *unused UNUSED)
{
  int fd = open ("/dev/null", O_RDONLY);
  CHECK (fd >= 0);
  CHECK (close (fd) == 0);
  return NULL;
}

/* Check that other threads can use the table of descriptors. */
static inline void
check_not_locked (void)
{
  CHECK (ends (start_thread (open_file, NULL), SOON));
}

/* Check that what is sent to one socket arrives at the other. */
static inline void
check_transfer (int from, int to)
{
  char c = 0;
  CHECK (send_byte (from) == 1);
  CHECK (readable (to, SOON));
  CHECK (recv (to, &c, 1, 0) == 1 && c == 'x');
}

static inline void
check_connected (const int pair[2])
{
  check_transfer (pair[0], pair[1]);
  check_transfer (pair[1], pair[0]);
}

/* What the tests of streams send: each number is that of its position. */
static int numbers[1 << 20];

static inline void
make_numbers (void)
{
  for (int i = 0; i < 1 << 20; i++)
    {
      numbers[i] = i;
    }
}

/* Send all numbers, whenever there is space. */
static inline void
send_numbers (int fd, int flags)
{
  size_t sent = 0;
  while (sent < sizeof numbers)
    {
      ssize_t n = send (fd, (char *) numbers + sent, sizeof numbers - sent,
			flags);
      CHECK (n > 0 || FAILS (n, EAGAIN));
      sent += n > 0 ? n : 0;
      CHECK (writable (fd, SOON));
    }
}

/* Receive everything, and check that it's the start of numbers[], without a
   gap.  Return how many bytes it was.  This is for start_thread(). */
static inline void *
receive_numbers (void *fd)
{
  char *received = malloc (sizeof numbers);
  size_t bytes = 0;
  ssize_t n;
  while ((n = recv (*(int *) fd, received + bytes, sizeof numbers - bytes,
		    0)) > 0)
    {
      bytes += n;
    }
  CHECK (n == 0);
  CHECK (memcmp (received, numbers, bytes) == 0);
  return (void *) bytes;
}

/* Close a socket, and check that the thread in receive_numbers() got that many
   bytes. */
static inline void
check_received (int fd, pthread_t thread, size_t sent)
{
  void *bytes;
  CHECK (close (fd) == 0);
  CHECK (pthread_join (thread, &bytes) == 0);
  CHECK ((size_t) bytes == sent);
}

/* Check that connect() knows that a socket is connected already.  Linux first
   returns 0 if the program hasn't called connect() since then. */
static inline void
check_is_connected (int fd)
{
  CHECK (socket_error (fd) == 0);
  CHECK (connect_to_server (fd) == 0 || errno == EISCONN);
  CHECK (FAILS (connect_to_server (fd), EISCONN));
  CHECK (writable (fd, SOON));
}

/* Call run() often, and check that it doesn't leave handles open. */
static inline void
repeat (void (*run) (void))
{
  int before = 0;
  for (int i = 0; i < 40; i++)
    {
#ifdef __CYGWIN__
      if (i == 5)
	{
	  before = count_handles ();
	}
#endif
      run ();
    }
#ifdef __CYGWIN__
  CHECK (count_handles () < before + 20);
#else
  (void) before;
#endif
}

/* Let clients connect until the queue of the server is full.  The next one has
   to wait until somebody calls accept().  Then it can take a second to try
   again.  (On Windows, it gives up after 1 to 2 s.)  Return how many are in the
   queue. */
static inline int
fill_queue (void)
{
  for (int count = 0; ; count++)
    {
      int fd = new_socket (SOCK_STREAM);
      set_nonblocking (fd, true);
      CHECK (FAILS (connect_to_server (fd), EINPROGRESS));
      if (!writable (fd, 200))
	{
	  close (fd);
	  return count;
	}
      CHECK (socket_error (fd) == 0);
    }
}

/* Accept that many connections, and return the last one. */
static inline int
accept_all (int listener, int count)
{
  int fd = -1;
  for (int i = 0; i < count; i++)
    {
      CHECK ((fd = accept (listener, NULL, NULL)) >= 0);
    }
  return fd;
}

/* Connect two sockets and fill the client, so that its close() lingers for that
   many seconds.  Return how many bytes the peer has to get. */
static inline size_t
fill_pair (int pair[2], int seconds)
{
  struct linger linger = { 1, seconds };
  connect_pair (pair, 16384);
  set_option (pair[0], SO_LINGER, &linger, sizeof linger);
  return fill (pair[0]);
}
