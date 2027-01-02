/* unix.h: what the tests of Unix domain sockets share

   On Cygwin, these are TCP sockets.  bind() writes the port and a secret to the
   socket's file.  At first, the client sends the secret and its credentials,
   and then the server does so, too.  The server only does that in accept(), so
   unlike on Linux, connect() waits for accept(), or fails with EINPROGRESS if
   the socket is nonblocking. */

#include "test.h"
#include <sys/socket.h>
#include <sys/uio.h>
#include <sys/un.h>

/* Call bind() or connect() with the name of a file. */
static inline int
with_path (int (*call) (int, const struct sockaddr *, socklen_t), int fd,
	   const char *path)
{
  struct sockaddr_un name = { .sun_family = AF_UNIX };
  CHECK (strlen (path) < sizeof name.sun_path);
  strcpy (name.sun_path, path);
  return call (fd, (struct sockaddr *) &name, sizeof name);
}

static inline int
connect_to (int fd, const char *path)
{
  return with_path (connect, fd, path);
}

static inline int
new_socket (int flags)
{
  int fd = socket (AF_UNIX, SOCK_STREAM | flags, 0);
  CHECK (fd >= 0);
  return fd;
}

static inline int
new_server (const char *path, int flags)
{
  int server = new_socket (flags);
  CHECK (with_path (bind, server, path) == 0);
  CHECK (listen (server, 50) == 0);
  return server;
}

static inline int
accept_one (int server)
{
  int fd = accept (server, NULL, NULL);
  CHECK (fd >= 0);
  return fd;
}

/* A client that calls connect() in a thread of its own */
struct client
{
  int fd;
  const char *path;
  int error;		/* The errno of connect(), or 0 if it succeeded */
};

static inline void *
run_client (void *arg)
{
  struct client *client = arg;
  client->error = connect_to (client->fd, client->path) == 0 ? 0 : errno;
  return NULL;
}

/* Connect this new socket to the server.  Return the server's end. */
static inline int
connect_and_accept (int fd, int server, const char *path)
{
  struct client client = { fd, path, -1 };
  pthread_t thread = start_thread (run_client, &client);
  int accepted = accept_one (server);
  CHECK (pthread_join (thread, NULL) == 0);
  CHECK (client.error == 0);
  return accepted;
}

/* Start to connect a nonblocking socket. */
static inline void
begin_connect (int fd, const char *path)
{
  CHECK (connect_to (fd, path) == 0 || errno == EINPROGRESS);
}

/* Wait until that has finished.  Return its error, or 0 if it succeeded. */
static inline int
end_connect (int fd)
{
  int error;
  socklen_t size = sizeof error;
  CHECK (poll_one (fd, POLLOUT, 20000));
  CHECK (getsockopt (fd, SOL_SOCKET, SO_ERROR, &error, &size) == 0);
  return error;
}

/* Read exactly this text, waiting for it if necessary. */
static inline bool
reads (int fd, const char *text)
{
  for (; *text; text++)
    {
      char c;
      if (!readable (fd, 10000) || read (fd, &c, 1) != 1 || c != *text)
	{
	  return false;
	}
    }
  return true;
}

/* Is this the next datagram? */
static inline bool
reads_datagram (int fd, const char *text)
{
  char data[100];
  return readable (fd, 10000)
	 && read (fd, data, sizeof data) == (ssize_t) strlen (text)
	 && memcmp (data, text, strlen (text)) == 0;
}

static inline bool
writes (int fd, const char *text)
{
  ssize_t length = strlen (text);
  return write (fd, text, length) == length;
}

/* Is there an end-of-file, and nothing before it? */
static inline bool
at_eof (int fd)
{
  char c;
  return readable (fd, 10000) && read (fd, &c, 1) == 0;
}

/* Are these the two ends of a connection on which nothing was sent yet? */
static inline bool
are_connected (int a, int b)
{
  return writes (a, "ping") && reads (b, "ping") && writes (b, "pong")
	 && reads (a, "pong");
}

/* Return the process ID of the other side if its credentials are right,
   -1 otherwise.  (All processes of a test have the same user.) */
static inline pid_t
peer_pid (int fd)
{
  struct ucred cred;
  socklen_t size = sizeof cred;
  if (getsockopt (fd, SOL_SOCKET, SO_PEERCRED, &cred, &size) != 0
      || size != sizeof cred || cred.uid != geteuid ()
      || cred.gid != getegid ())
    {
      return -1;
    }
#ifdef __CYGWIN__
  uid_t uid;
  gid_t gid;
  if (getpeereid (fd, &uid, &gid) != 0 || uid != cred.uid || gid != cred.gid)
    {
      return -1;
    }
#endif
  return cred.pid;
}

/* Is that the name, according to getsockname() or getpeername()?  "" means
   that the socket has none. */
static inline bool
has_name (int (*get_name) (int, struct sockaddr *, socklen_t *), int fd,
	  const char *path)
{
  struct sockaddr_un name = { .sun_family = 99, .sun_path = "?" };
  socklen_t size = sizeof name, unnamed = sizeof name.sun_family;
  CHECK (get_name (fd, (struct sockaddr *) &name, &size) == 0);
  CHECK (name.sun_family == AF_UNIX);
  return *path ? size == unnamed + (socklen_t) strlen (path) + 1
		 && strcmp (name.sun_path, path) == 0
	       : size == unnamed;
}

/* Is that server the one behind the path? */
static inline bool
reaches (const char *path, int server)
{
  int fd = new_socket (0), accepted = connect_and_accept (fd, server, path);
  bool passed = are_connected (fd, accepted);
  close (fd);
  close (accepted);
  return passed;
}

/* Return the errno if a new socket can't connect, or 0. */
static inline int
connect_error (const char *path)
{
  int fd = new_socket (0), error = connect_to (fd, path) == 0 ? 0 : errno;
  close (fd);
  return error;
}

/* Let a program talk to the socket through its standard input and output, as
   inetd does. */
static inline void
run_cat (void *fd)
{
  CHECK (dup2 (*(int *) fd, 0) == 0 && dup2 (*(int *) fd, 1) == 1);
  CHECK (!isatty (0));
  execlp ("cat", "cat", NULL);
  CHECK (!"exec");
}
