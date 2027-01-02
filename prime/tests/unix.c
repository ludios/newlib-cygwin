/* unix.c: Unix domain sockets, except for connect(), see unix-connect.c */

#include "unix.h"
#include <netinet/in.h>
#include <sys/ioctl.h>

/* Send back what the clients send, for so many clients one after another. */
static void
serve_echo (int server, int clients)
{
  while (clients--)
    {
      char data[1000];
      ssize_t length;
      int fd = accept_one (server);
      while ((length = read (fd, data, sizeof data)) > 0)
	{
	  CHECK (write (fd, data, length) == length);
	}
      CHECK (length == 0);
      close (fd);
    }
}

TEST (echo, 20, "a client can talk to a server in another process")
{
  int server = new_server ("server", 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      serve_echo (server, 3);
      _exit (0);
    }
  for (int i = 0; i < 3; i++)
    {
      int fd = new_socket (0);
      CHECK (connect_to (fd, "server") == 0);
      CHECK (writes (fd, "hello") && reads (fd, "hello"));
      CHECK (writes (fd, "again") && shutdown (fd, SHUT_WR) == 0);
      CHECK (reads (fd, "again") && at_eof (fd));
      close (fd);
    }
  CHECK (succeeds (pid));
}

/* 32 MB of numbers, in blocks of different sizes */
enum { NUMBERS = 8 << 20, BLOCK = 50000 };

static void *
send_numbers (void *fd)
{
  int *numbers = malloc (BLOCK * sizeof *numbers);
  for (int sent = 0, count; sent < NUMBERS; sent += count)
    {
      count = 1 + sent % BLOCK;
      count = count < NUMBERS - sent ? count : NUMBERS - sent;
      for (int i = 0; i < count; i++)
	{
	  numbers[i] = sent + i;
	}
      ssize_t size = count * sizeof *numbers;
      CHECK (write (*(int *) fd, numbers, size) == size);
    }
  free (numbers);
  CHECK (shutdown (*(int *) fd, SHUT_WR) == 0);
  return NULL;
}

static void
receive_numbers (void *fd)
{
  FILE *file = fdopen (dup (*(int *) fd), "r");
  CHECK (file);
  for (int i = 0; i < NUMBERS; i++)
    {
      int number;
      CHECK (fread (&number, sizeof number, 1, file) == 1);
      CHECK (number == i);
    }
  CHECK (fgetc (file) == EOF && !ferror (file));
  fclose (file);
}

TEST (much_data, 30, "much data arrives in order")
{
  int fds[2];
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  pid_t pid = start_child (receive_numbers, &fds[1]);
  send_numbers (&fds[0]);
  CHECK (succeeds (pid));
}

/* Writes and reads of these sizes often fill and empty the small buffers of
   both_directions. */
enum { ROUNDS = 8000, WRITTEN = 4000, READ = 3000 };

static void *
send_blocks (void *fd)
{
  static char data[WRITTEN];
  for (int i = 0; i < ROUNDS; i++)
    {
      CHECK (write (*(int *) fd, data, sizeof data) == sizeof data);
    }
  return NULL;
}

static void *
receive_blocks (void *fd)
{
  char data[READ];
  for (int left = ROUNDS * WRITTEN; left > 0;)
    {
      ssize_t length = read (*(int *) fd, data, sizeof data);
      CHECK (length > 0);
      left -= length;
    }
  return NULL;
}

RARE (both_directions, 40, "one thread can send while another one receives")
{
  int fds[2], size = 8192;
  pthread_t threads[4];
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  for (int i = 0; i < 2; i++)
    {
      CHECK (setsockopt (fds[i], SOL_SOCKET, SO_SNDBUF, &size, sizeof size)
	     == 0);
      CHECK (setsockopt (fds[i], SOL_SOCKET, SO_RCVBUF, &size, sizeof size)
	     == 0);
    }
  for (int i = 0; i < 2; i++)
    {
      threads[i] = start_thread (send_blocks, &fds[i]);
      threads[2 + i] = start_thread (receive_blocks, &fds[i]);
    }
  for (int i = 0; i < 4; i++)
    {
      CHECK (pthread_join (threads[i], NULL) == 0);
    }
}

TEST (many_clients, 30, "a server can have many clients at once")
{
  enum { CLIENTS = 40 };
  struct client clients[CLIENTS];
  pthread_t threads[CLIENTS];
  int accepted[CLIENTS], server = new_server ("server", 0);

  for (int i = 0; i < CLIENTS; i++)
    {
      clients[i] = (struct client) { new_socket (0), "server", -1 };
      threads[i] = start_thread (run_client, &clients[i]);
    }
  for (int i = 0; i < CLIENTS; i++)
    {
      accepted[i] = accept_one (server);
    }
  for (int i = 0; i < CLIENTS; i++)
    {
      char number = i;
      CHECK (pthread_join (threads[i], NULL) == 0 && clients[i].error == 0);
      CHECK (write (clients[i].fd, &number, 1) == 1);
    }
  /* The server may have accepted them in any order. */
  for (int i = 0; i < CLIENTS; i++)
    {
      char number;
      CHECK (read (accepted[i], &number, 1) == 1);
      CHECK (are_connected (clients[(int) number].fd, accepted[i]));
      clients[(int) number].fd = -1;
    }
}

/* accept() with the address of the peer */
static int
accept_name (int fd, struct sockaddr *name, socklen_t *size)
{
  int accepted = accept (fd, name, size);
  return accepted < 0 ? -1 : close (accepted);
}

TEST (names, 20, "getsockname(), getpeername() and accept() know the names")
{
  int server = new_server ("server", 0), fd = new_socket (0);
  CHECK (has_name (getsockname, server, "server"));
  CHECK (has_name (getsockname, fd, ""));
  int accepted = connect_and_accept (fd, server, "server");
  CHECK (has_name (getpeername, fd, "server"));
  CHECK (has_name (getsockname, fd, ""));
  CHECK (has_name (getpeername, accepted, ""));
  CHECK (has_name (getsockname, accepted, "server"));

  struct client client = { new_socket (0), "server", -1 };
  pthread_t thread = start_thread (run_client, &client);
  CHECK (has_name (accept_name, server, ""));
  CHECK (pthread_join (thread, NULL) == 0 && client.error == 0);
}

TEST (file, 20, "the socket's file can be linked, renamed, and deleted")
{
  struct stat st;
  int server = new_server ("server", 0);
  CHECK (chmod ("server", 0600) == 0 && stat ("server", &st) == 0);
  CHECK (st.st_mode == (S_IFSOCK | 0600));
  CHECK (reaches ("./server", server));

  /* ssh does this for ControlMaster. */
  CHECK (link ("server", "linked") == 0 && unlink ("server") == 0);
  CHECK (reaches ("linked", server));
  CHECK (rename ("linked", "renamed") == 0);
  CHECK (symlink ("renamed", "symlink") == 0);
  CHECK (reaches ("symlink", server));

  int second = new_socket (0);
  CHECK (with_path (bind, second, "renamed") == -1 && errno == EADDRINUSE);
  CHECK (with_path (bind, second, "second") == 0 && listen (second, 1) == 0);
  CHECK (reaches ("second", second) && reaches ("renamed", server));
  CHECK (unlink ("renamed") == 0);
  CHECK (connect_error ("renamed") == ENOENT);
}

TEST (stale_file, 20, "a new server can replace the file of one that has ended")
{
  close (new_server ("server", 0));
  CHECK (connect_error ("server") == ECONNREFUSED);
  CHECK (unlink ("server") == 0);
  CHECK (reaches ("server", new_server ("server", 0)));
}

TEST (not_a_server, 20, "connect() fails if the file isn't that of a server")
{
  CHECK (connect_error ("missing") == ENOENT);
  CHECK (mkdir ("directory", 0700) == 0);
  CHECK (connect_error ("directory/missing/server") == ENOENT);
  close (creat ("file", 0600));
#ifdef __CYGWIN__
  CHECK (connect_error ("file") == EBADF);
#else
  CHECK (connect_error ("file") == ECONNREFUSED);
#endif
  int fd = socket (AF_UNIX, SOCK_DGRAM, 0);
  CHECK (with_path (bind, fd, "datagrams") == 0);
  CHECK (connect_error ("datagrams") == EPROTOTYPE);
}

static int
new_datagram_socket (const char *path)
{
  int fd = socket (AF_UNIX, SOCK_DGRAM, 0);
  CHECK (fd >= 0);
  CHECK (!path || with_path (bind, fd, path) == 0);
  return fd;
}

static ssize_t
send_to (int fd, const char *path)
{
  struct sockaddr_un name = { .sun_family = AF_UNIX };
  strcpy (name.sun_path, path);
  return sendto (fd, "x", 1, 0, (struct sockaddr *) &name, sizeof name);
}

FIX (permission, 20, "connect() and sendto() need write permission")
{
  int fd = new_datagram_socket (NULL);
  new_server ("server", 0);
  new_datagram_socket ("datagrams");
  CHECK (chmod ("server", 0444) == 0 && chmod ("datagrams", 0444) == 0);
  if (access ("server", W_OK) == 0)
    {
      SKIP ("This user can write to all files");
    }
  CHECK (connect_to (new_socket (SOCK_NONBLOCK), "server") == -1);
  CHECK (errno == EACCES);
  CHECK (connect_to (fd, "datagrams") == -1 && errno == EACCES);
  CHECK (send_to (fd, "datagrams") == -1 && errno == EACCES);
  CHECK (chmod ("datagrams", 0600) == 0 && send_to (fd, "datagrams") == 1);
}

#ifdef __CYGWIN__
/* The file contains a secret that a client needs, so those who may not connect
   must not read it. */
static bool
has_mode (const char *path, mode_t mode)
{
  struct stat st;
  CHECK (stat (path, &st) == 0);
  return st.st_mode == (S_IFSOCK | mode);
}

FIX (secret, 20, "only who can write to a socket's file can read it")
{
  umask (022);
  new_server ("server", 0);
  CHECK (has_mode ("server", 0600));
  CHECK (chmod ("server", 0755) == 0 && has_mode ("server", 0711));
  CHECK (chmod ("server", 0222) == 0 && has_mode ("server", 0666));
  umask (002);
  new_datagram_socket ("datagrams");
  CHECK (has_mode ("datagrams", 0660));
}
#endif

FIX (symlink, 20, "bind() doesn't follow a symbolic link")
{
  CHECK (symlink ("target", "link") == 0);
  CHECK (with_path (bind, new_socket (0), "link") == -1);
  CHECK (errno == EADDRINUSE && access ("target", F_OK) == -1);
}

/* Do all functions that receive something fail with EINVAL? */
static bool
cannot_receive (int fd)
{
  char c;
  struct iovec iov = { &c, 1 };
  struct msghdr message = { .msg_iov = &iov, .msg_iovlen = 1 };
  bool passed = true;
  for (int nonblocking = 1; nonblocking >= 0; nonblocking--)
    {
      set_nonblocking (fd, nonblocking);
      passed = passed && recv (fd, &c, 1, 0) == -1 && errno == EINVAL
	       && recv (fd, &c, 1, MSG_PEEK) == -1 && errno == EINVAL
	       && recvmsg (fd, &message, 0) == -1 && errno == EINVAL
	       && read (fd, &c, 1) == -1 && errno == EINVAL;
    }
  return passed;
}

FIX (receive_unconnected, 20, "recv() fails at once if nobody is connected")
{
  char c;
  int fd = new_socket (0), datagrams = socket (AF_UNIX, SOCK_DGRAM, 0);
  CHECK (cannot_receive (fd));
  CHECK (with_path (bind, fd, "server") == 0);
  CHECK (cannot_receive (fd));
  CHECK (listen (fd, 1) == 0);
  CHECK (cannot_receive (fd));
  close (fd);

  fd = new_socket (0);
  CHECK (connect_to (fd, "server") == -1 && errno == ECONNREFUSED);
  CHECK (cannot_receive (fd));

  /* But a datagram might arrive. */
  CHECK (recv (datagrams, &c, 1, MSG_DONTWAIT) == -1 && errno == EAGAIN);
}

/* What a thread waits for, and what the function returned */
static int waiting_fd, result;

static void *
receive (void *unused UNUSED)
{
  char c;
  result = recv (waiting_fd, &c, 1, 0);
  return NULL;
}

static void *
accept_client (void *unused UNUSED)
{
  result = accept (waiting_fd, NULL, NULL);
  return NULL;
}

TEST (shutdown, 20, "shutdown() ends one direction, or both")
{
  int fds[2];
  char c;
  signal (SIGPIPE, SIG_IGN);
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  CHECK (writes (fds[0], "last") && shutdown (fds[0], SHUT_WR) == 0);
  CHECK (write (fds[0], "x", 1) == -1 && errno == EPIPE);
  CHECK (reads (fds[1], "last") && at_eof (fds[1]));
  CHECK (writes (fds[1], "still open") && reads (fds[0], "still open"));

  waiting_fd = fds[0];
  pthread_t thread = start_thread (receive, NULL);
  CHECK (!ends (thread, 100));
  CHECK (shutdown (fds[0], SHUT_RD) == 0);
  CHECK (pthread_join (thread, NULL) == 0 && result == 0);
  CHECK (recv (fds[0], &c, 1, 0) == 0);

  waiting_fd = new_server ("server", 0);
  thread = start_thread (accept_client, NULL);
  CHECK (!ends (thread, 100));
  CHECK (shutdown (waiting_fd, SHUT_RD) == 0);
  CHECK (pthread_join (thread, NULL) == 0 && result == -1);
}

FIX (shutdown_first, 20, "connect() works after shutdown()")
{
  int server = new_server ("server", 0);
  char c;
  signal (SIGPIPE, SIG_IGN);
  int fd = new_socket (0);
  CHECK (shutdown (fd, SHUT_RD) == 0);
  int accepted = connect_and_accept (fd, server, "server");
  CHECK (recv (fd, &c, 1, 0) == 0);
  CHECK (recv (fd, &c, 1, MSG_DONTWAIT) == 0);
  CHECK (writes (fd, "hello") && reads (accepted, "hello"));

  /* On Linux, write() fails after this.  Winsock doesn't know about it. */
  fd = new_socket (0);
  CHECK (shutdown (fd, SHUT_WR) == 0);
  accepted = connect_and_accept (fd, server, "server");
  CHECK (writes (accepted, "hello") && reads (fd, "hello"));
}

TEST (credentials, 20, "SO_PEERCRED tells who called connect() and listen()")
{
  int server = new_server ("server", 0);
  pid_t client = fork ();
  CHECK (client >= 0);
  if (client == 0)
    {
      int fd = new_socket (0);
      CHECK (connect_to (fd, "server") == 0);
      CHECK (peer_pid (fd) == getppid () && peer_pid (dup (fd)) == getppid ());
      CHECK (at_eof (fd));
      _exit (0);
    }
  /* It doesn't matter who calls accept(). */
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (peer_pid (accept_one (server)) == client);
      _exit (0);
    }
  CHECK (succeeds (pid) && succeeds (client));
}

FIX (accept4_flags, 20, "accept4() respects its flags, not the server's")
{
  for (int i = 0; i < 8; i++)
    {
      int flags = (i & 1 ? SOCK_NONBLOCK : 0) | (i & 2 ? SOCK_CLOEXEC : 0);
      int server = new_server ("server", i & 4 ? SOCK_CLOEXEC : 0);
      struct client client = { new_socket (0), "server", -1 };
      pthread_t thread = start_thread (run_client, &client);
      int fd = accept4 (server, NULL, NULL, flags);
      CHECK (fd >= 0);
      CHECK (fcntl (fd, F_GETFD) == (i & 2 ? FD_CLOEXEC : 0));
      CHECK ((fcntl (fd, F_GETFL) & O_NONBLOCK) == (i & 1 ? O_NONBLOCK : 0));
      CHECK (pthread_join (thread, NULL) == 0 && client.error == 0);
      CHECK (are_connected (client.fd, fd));
      CHECK (unlink ("server") == 0);
    }
  int server = new_server ("server", 0);
  CHECK (accept4 (server, NULL, NULL, O_APPEND) == -1 && errno == EINVAL);
}

TEST (efault, 20, "invalid pointers don't break a connection")
{
  int server = new_server ("server", 0), fd = new_socket (0);
  int accepted = connect_and_accept (fd, server, "server");
  struct sockaddr *bad = (struct sockaddr *) 8;
  struct iovec iov = { bad, 1 };
  struct msghdr message = { .msg_iov = &iov, .msg_iovlen = 1 };
  socklen_t size = sizeof (struct sockaddr_un);
  CHECK (writes (accepted, "x") && readable (fd, 10000));
  CHECK (send (fd, bad, 1, 0) == -1 && errno == EFAULT);
  CHECK (sendmsg (fd, &message, 0) == -1 && errno == EFAULT);
  CHECK (connect (fd, bad, size) == -1 && errno == EFAULT);
  CHECK (getsockname (fd, bad, &size) == -1 && errno == EFAULT);
  CHECK (getpeername (fd, bad, &size) == -1 && errno == EFAULT);
  size = sizeof (struct ucred);
  CHECK (getsockopt (fd, SOL_SOCKET, SO_PEERCRED, bad, &size) == -1);
  CHECK (errno == EFAULT);
  /* Don't try recv().  On Cygwin, that does break the connection. */
  CHECK (reads (fd, "x") && are_connected (fd, accepted));
}

static void *
open_and_close (void *unused UNUSED)
{
  CHECK (close (open ("/dev/null", O_RDONLY)) == 0);
  return NULL;
}

FIX (accept_efault, 20, "accept() with a bad pointer closes the connection")
{
  int server = new_server ("server", 0);
  socklen_t size = sizeof (struct sockaddr_un);
  struct client client = { new_socket (0), "server", -1 };
  pthread_t thread = start_thread (run_client, &client);
  CHECK (accept (server, (struct sockaddr *) 8, &size) == -1);
  CHECK (errno == EFAULT);
  /* This needs the lock of the descriptor table, in another thread. */
  CHECK (pthread_join (start_thread (open_and_close, NULL), NULL) == 0);
  CHECK (pthread_join (thread, NULL) == 0 && client.error == 0);
  CHECK (at_eof (client.fd));
  CHECK (reaches ("server", server));
}

TEST (shared_server, 30, "several processes can call accept() for one server")
{
  enum { PROCESSES = 4, CLIENTS = 40 };
  pid_t pids[PROCESSES];
  int server = new_server ("server", 0);
  for (int i = 0; i < PROCESSES; i++)
    {
      pids[i] = fork ();
      CHECK (pids[i] >= 0);
      if (pids[i] == 0)
	{
	  serve_echo (server, CLIENTS / PROCESSES);
	  _exit (0);
	}
    }
  for (int i = 0; i < CLIENTS; i++)
    {
      int fd = new_socket (0);
      CHECK (connect_to (fd, "server") == 0);
      CHECK (writes (fd, "hello") && reads (fd, "hello"));
      close (fd);
    }
  for (int i = 0; i < PROCESSES; i++)
    {
      CHECK (succeeds (pids[i]));
    }
}

TEST (no_descriptors, 20, "a server can go on after accept() fails with EMFILE")
{
  int server = new_server ("server", 0), last = -1, fd;
  struct client client = { new_socket (0), "server", -1 };
  while ((fd = dup (server)) >= 0)
    {
      last = fd;
    }
  CHECK (errno == EMFILE);
  pthread_t thread = start_thread (run_client, &client);
  CHECK (accept (server, NULL, NULL) == -1 && errno == EMFILE);
  CHECK (pthread_join (thread, NULL) == 0);
  close (last);
  close (last - 1);
#ifdef __CYGWIN__
  CHECK (client.error || at_eof (client.fd));
  close (client.fd);
  CHECK (reaches ("server", server));
#else
  /* This client is still waiting. */
  CHECK (are_connected (client.fd, accept_one (server)));
#endif
}

TEST (nonblocking_server, 20, "a server can wait for clients with poll()")
{
  int server = new_server ("server", SOCK_NONBLOCK);
  CHECK (accept (server, NULL, NULL) == -1 && errno == EAGAIN);
  CHECK (!readable (server, 50));
  struct client client = { new_socket (0), "server", -1 };
  pthread_t thread = start_thread (run_client, &client);
  CHECK (readable (server, 10000));
  int fd = accept_one (server);
  CHECK (pthread_join (thread, NULL) == 0 && client.error == 0);
  CHECK (!readable (server, 0) && !readable (fd, 0));
  set_nonblocking (fd, false);
  CHECK (are_connected (client.fd, fd));
}

TEST (pair, 20, "socketpair() makes two connected sockets")
{
  int fds[2];
  char c;
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  CHECK (are_connected (fds[0], fds[1]));
  CHECK (peer_pid (fds[0]) == getpid () && peer_pid (fds[1]) == getpid ());
  CHECK (has_name (getpeername, fds[0], ""));
  close (fds[1]);
  CHECK (at_eof (fds[0]));

  CHECK (socketpair (AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0,
		     fds) == 0);
  for (int i = 0; i < 2; i++)
    {
      CHECK (fcntl (fds[i], F_GETFD) == FD_CLOEXEC);
      CHECK (read (fds[i], &c, 1) == -1 && errno == EAGAIN);
      CHECK (poll_one (fds[i], POLLIN | POLLOUT, 0) == POLLOUT);
    }
}

/* Connect many sockets to a port that socketpair() might use soon. */
struct strangers
{
  int fds[40];
  struct sockaddr_in name;
  volatile bool ready;
};

static void *
connect_strangers (void *arg)
{
  struct strangers *s = arg;
  s->ready = true;
  for (int i = 0; i < 40; i++)
    {
      connect (s->fds[i], (struct sockaddr *) &s->name, sizeof s->name);
    }
  return NULL;
}

/* On Cygwin, socketpair() connects two TCP sockets, and Windows uses the ports
   one after another. */
RARE (pair_strangers, 40, "socketpair() doesn't connect to somebody else")
{
  for (int i = 0; i < 20; i++)
    {
      struct strangers s = { .ready = false };
      socklen_t size = sizeof s.name;
      int fds[2];
      for (int j = 0; j < 40; j++)
	{
	  s.fds[j] = socket (AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
	  s.name = (struct sockaddr_in) { .sin_family = AF_INET };
	  s.name.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
	  CHECK (bind (s.fds[j], (struct sockaddr *) &s.name, size) == 0);
	}
      CHECK (getsockname (s.fds[39], (struct sockaddr *) &s.name, &size) == 0);
      s.name.sin_port = htons (ntohs (s.name.sin_port) + 1);
      pthread_t thread = start_thread (connect_strangers, &s);
      while (!s.ready)
	{
	}
      CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
      CHECK (are_connected (fds[0], fds[1]));
      CHECK (pthread_join (thread, NULL) == 0);
      close (fds[0]);
      close (fds[1]);
      for (int j = 0; j < 40; j++)
	{
	  close (s.fds[j]);
	}
    }
}

TEST (datagrams, 20, "datagram sockets keep the messages apart")
{
  char data[100];
  int fd = socket (AF_UNIX, SOCK_DGRAM, 0), pair[2];
  int server = socket (AF_UNIX, SOCK_DGRAM, 0);
  CHECK (with_path (bind, server, "server") == 0);
  CHECK (!readable (server, 0) && writable (server, 0));

  struct sockaddr_un name = { AF_UNIX, "server" };
  CHECK (sendto (fd, "to", 2, 0, (struct sockaddr *) &name, sizeof name) == 2);
  CHECK (connect_to (fd, "server") == 0);
  CHECK (has_name (getpeername, fd, "server"));
  CHECK (writes (fd, "first") && writes (fd, "second"));
  CHECK (readable (server, 10000));
  CHECK (recv (server, data, sizeof data, 0) == 2);
  CHECK (recv (server, data, sizeof data, MSG_PEEK) == 5);
  /* The rest of a message is lost. */
  CHECK (recv (server, data, 3, 0) == 3 && memcmp (data, "fir", 3) == 0);
  CHECK (recvfrom (server, data, sizeof data, 0, NULL, NULL) == 6);
  CHECK (recv (server, data, sizeof data, MSG_DONTWAIT) == -1);
  CHECK (errno == EAGAIN);

  name.sun_family = AF_UNSPEC;
  CHECK (connect (fd, (struct sockaddr *) &name, sizeof name) == 0);
  CHECK (write (fd, "x", 1) == -1);

  CHECK (socketpair (AF_UNIX, SOCK_DGRAM, 0, pair) == 0);
  CHECK (writes (pair[0], "one") && writes (pair[0], "more"));
  CHECK (recv (pair[1], data, sizeof data, 0) == 3);
  CHECK (recv (pair[1], data, sizeof data, 0) == 4);
}

TEST (datagram_sizes, 20, "a datagram can have any size up to 65000 bytes")
{
  static char sent[65000], received[65000], byte;
  int sizes[] = { 0, 1, 2, 1000, 65000 }, fds[2];
  CHECK (socketpair (AF_UNIX, SOCK_DGRAM, 0, fds) == 0);
  memset (sent, 'x', sizeof sent);
  for (int i = 0; i < 5; i++)
    {
      int size = sizes[i];
      struct iovec out[] = { { sent, size / 3 }, { sent, size - size / 3 } };
      struct iovec in[] = { { received, size / 2 }, { NULL, 0 },
			    { received + size / 2, sizeof received / 2 } };
      struct msghdr to = { .msg_iov = out, .msg_iovlen = 2 };
      struct msghdr from = { .msg_iov = in, .msg_iovlen = 3 };
      memset (received, 0, sizeof received);
      CHECK (sendmsg (fds[0], &to, 0) == size && writes (fds[0], "next"));
      CHECK (readable (fds[1], 10000));
      CHECK (recv (fds[1], &byte, 1, MSG_PEEK) == (size > 0));
      CHECK (recvmsg (fds[1], &from, 0) == size);
      CHECK (memcmp (received, sent, size) == 0);
      CHECK (size == sizeof received || received[size] == 0);
      CHECK (readable (fds[1], 10000) && read (fds[1], received, 10) == 4);
    }
}

FIX (datagram_fionread, 20, "FIONREAD returns the size of the next datagram")
{
  char data[10];
  int fds[2], size = -1;
  CHECK (socketpair (AF_UNIX, SOCK_DGRAM, 0, fds) == 0);
  CHECK (ioctl (fds[1], FIONREAD, &size) == 0 && size == 0);
  CHECK (writes (fds[0], "first") && writes (fds[0], "second"));
  CHECK (readable (fds[1], 10000));
  CHECK (ioctl (fds[1], FIONREAD, &size) == 0 && size == 5);
  CHECK (ioctl (fds[1], FIONREAD, invalid) == -1 && errno == EFAULT);
  CHECK (read (fds[1], data, 10) == 5 && read (fds[1], data, 10) == 6);
  CHECK (ioctl (fds[1], FIONREAD, &size) == 0 && size == 0);

  size = -1;
  CHECK (shutdown (fds[1], SHUT_RD) == 0);
  CHECK (ioctl (fds[1], FIONREAD, &size) == 0 && size == 0);
  size = -1;
  CHECK (ioctl (new_datagram_socket (NULL), FIONREAD, &size) == 0);
  CHECK (size == 0);
}

TEST (datagram_reply, 20, "a datagram server can reply to its clients")
{
  struct sockaddr_un name;
  struct sockaddr *from = (struct sockaddr *) &name;
  socklen_t size = sizeof name;
  int server = new_datagram_socket ("server");
  int client = new_datagram_socket ("client");

  CHECK (connect_to (client, "server") == 0 && writes (client, "ab"));
  CHECK (recvfrom (server, &(char) { 0 }, 1, 0, from, &size) == 1);
  CHECK (sendto (server, "sendto", 6, 0, from, size) == 6);
  CHECK (reads_datagram (client, "sendto"));
  CHECK (connect (server, from, size) == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      _exit (!writes (dup (server), "write"));
    }
  CHECK (succeeds (pid) && reads_datagram (client, "write"));
}

FIX (datagram_to_stream, 20, "sendto() fails if that isn't a datagram socket")
{
  int server = new_server ("server", 0), fd = new_datagram_socket (NULL);
  CHECK (send_to (fd, "server") == -1 && errno == EPROTOTYPE);
  CHECK (connect_to (fd, "server") == -1 && errno == EPROTOTYPE);
  CHECK (!readable (server, 0));
}

TEST (messages, 20, "recvmsg() and recv() respect their flags and vectors")
{
  int fds[2], available;
  char a[4] = "", b[4] = "";
  struct iovec out[] = { { "ab", 2 }, { "", 0 }, { "cdefgh", 6 } };
  struct iovec in[] = { { a, 3 }, { b, 3 } };
  struct msghdr sent = { .msg_iov = out, .msg_iovlen = 3 };
  struct msghdr received = { .msg_iov = in, .msg_iovlen = 2, .msg_flags = -1 };

  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  CHECK (sendmsg (fds[0], &sent, 0) == 8);
  CHECK (readable (fds[1], 10000));
  CHECK (ioctl (fds[1], FIONREAD, &available) == 0 && available == 8);
  CHECK (recv (fds[1], a, 1, MSG_PEEK) == 1 && a[0] == 'a');
  CHECK (recvmsg (fds[1], &received, 0) == 6 && received.msg_flags == 0);
  CHECK (strcmp (a, "abc") == 0 && strcmp (b, "def") == 0);
  CHECK (readable (fds[1], 10000) && reads (fds[1], "gh"));
  CHECK (recv (fds[1], a, 1, MSG_DONTWAIT) == -1 && errno == EAGAIN);

  /* MSG_WAITALL waits for the rest. */
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (writes (fds[0], "ij"));
      sleep_ms (100);
      CHECK (writes (fds[0], "k"));
      _exit (0);
    }
  CHECK (recv (fds[1], a, 3, MSG_WAITALL) == 3 && strcmp (a, "ijk") == 0);
  CHECK (succeeds (pid));
}

FIX (waitall_ends, 20, "MSG_WAITALL doesn't wait after the end of the data")
{
  int fds[2];
  char data[5];
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  CHECK (writes (fds[0], "ab"));
  CHECK (close (fds[0]) == 0);
  CHECK (recv (fds[1], data, sizeof data, MSG_WAITALL) == 2);
  CHECK (recv (fds[1], data, sizeof data, MSG_WAITALL) == 0);
}

TEST (full, 20, "poll() and send() know whether there is space")
{
  static char data[10000];
  int fds[2];
  ssize_t length, sent = 0;
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  CHECK (writable (fds[0], 0));
  while ((length = send (fds[0], data, sizeof data, MSG_DONTWAIT)) > 0)
    {
      sent += length;
    }
  CHECK (length == -1 && errno == EAGAIN);
  CHECK (!writable (fds[0], 100));
  set_nonblocking (fds[0], true);
  CHECK (write (fds[0], data, sizeof data) == -1 && errno == EAGAIN);
  for (; sent > 0; sent -= length)
    {
      CHECK ((length = read (fds[1], data, sizeof data)) > 0);
    }
  CHECK (sent == 0 && writable (fds[0], 10000));
  CHECK (are_connected (fds[0], fds[1]));
}

TEST (close_sends, 20, "close() doesn't wait, and all data still arrives")
{
  static char data[1000];
  struct linger linger = { 1, 30 };
  int fds[2];
  ssize_t length, sent = 0;
  CHECK (socketpair (AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds) == 0);
  CHECK (setsockopt (fds[0], SOL_SOCKET, SO_LINGER, &linger, sizeof linger)
	 == 0);
  while ((length = write (fds[0], data, sizeof data)) > 0)
    {
      sent += length;
    }
  double begin = now ();
  CHECK (close (fds[0]) == 0 && now () - begin < 15000);
  set_nonblocking (fds[1], false);
  while ((length = read (fds[1], data, sizeof data)) > 0)
    {
      sent -= length;
    }
  CHECK (length == 0 && sent == 0);
}

TEST (timeouts, 20, "recv() and send() respect their timeouts")
{
  static char data[10000];
  struct timeval timeout = { 0, 200000 };
  int fds[2];
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  CHECK (setsockopt (fds[0], SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout)
	 == 0);
  CHECK (setsockopt (fds[0], SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof timeout)
	 == 0);
  double begin = now ();
  CHECK (recv (fds[0], data, 1, 0) == -1 && errno == EAGAIN);
  CHECK (now () - begin > 190);
  while (send (fds[0], data, sizeof data, MSG_DONTWAIT) > 0)
    {
    }
  begin = now ();
  CHECK (send (fds[0], data, sizeof data, 0) == -1 && errno == EAGAIN);
  CHECK (now () - begin > 190);
}

TEST (exec, 20, "a program can use a socket that it inherits")
{
  int fd = new_socket (SOCK_CLOEXEC), server = new_server ("server", 0);
  close (0);
  int accepted = connect_and_accept (fd, server, "server");
  CHECK (accepted == 0);
  pid_t pid = start_child (run_cat, &accepted);
  close (accepted);
  CHECK (writes (fd, "hello") && reads (fd, "hello"));
  /* If cat had inherited the client's end, too, it wouldn't end. */
  close (fd);
  CHECK (succeeds (pid));
}

TEST (child_closes, 20, "a socket stays open if a child closes its copy")
{
  int fds[2];
  CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
  waiting_fd = fds[0];
  pthread_t thread = start_thread (receive, NULL);
  for (int i = 0; i < 5; i++)
    {
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  _exit (close (fds[0]) || close (fds[1]));
	}
      CHECK (succeeds (pid));
      CHECK (!ends (thread, 20));
    }
  CHECK (writes (fds[1], "x"));
  CHECK (pthread_join (thread, NULL) == 0 && result == 1);
}

#ifdef __CYGWIN__

/* On Linux, a thread that waits doesn't notice that another one closes the
   descriptor. */

static void *
poll_waiting (void *unused UNUSED)
{
  result = poll_one (waiting_fd, POLLIN, -1);
  return NULL;
}

/* Close the descriptor while run() waits for it, and return its result.  Open
   some pipes at once, which get the values of the handles that were closed. */
static int
result_after_close (void *(*run) (void *), int fd)
{
  int fds[20];
  /* The pipes mustn't get its number, or poll() would go on with one. */
  CHECK ((waiting_fd = fcntl (fd, F_DUPFD, 100)) >= 100 && close (fd) == 0);
  pthread_t thread = start_thread (run, NULL);
  CHECK (!ends (thread, 100));
  CHECK (close (waiting_fd) == 0);
  for (int i = 0; i < 20; i += 2)
    {
      CHECK (pipe (&fds[i]) == 0);
    }
  CHECK (ends (thread, 10000));
  for (int i = 0; i < 20; i++)
    {
      close (fds[i]);
    }
  return result;
}

FIX (close_waiting, 30, "recv(), accept() and poll() notice close() at once")
{
  /* Without the fixes, it ends in time once in a while. */
  for (int i = 0; i < 3; i++)
    {
      int fds[2];
      CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
      CHECK (result_after_close (receive, fds[0]) == -1);
      CHECK (at_eof (fds[1]));
      CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
      CHECK (result_after_close (poll_waiting, fds[0]) == POLLNVAL);
      int server = new_server ("server", 0);
      CHECK (result_after_close (accept_client, server) == -1);
      CHECK (unlink ("server") == 0);
    }
}

TEST (handles, 20, "sockets leave no handles open")
{
  int server = new_server ("server", 0), before = 0, fds[2];
  for (int i = 0; i < 40; i++)
    {
      if (i == 10)
	{
	  before = count_handles ();
	}
      close (new_socket (0));
      CHECK (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0);
      CHECK (dup2 (fds[0], fds[1]) == fds[1]);
      close (fds[0]);
      close (fds[1]);
      CHECK (reaches ("server", server));
      CHECK (connect_error ("missing") == ENOENT);
    }
  CHECK (count_handles () < before + 10);
}

#endif
