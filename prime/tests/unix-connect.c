/* unix-connect.c: connect() for Unix domain sockets: how it waits for the
   server, and that other threads and processes can use the socket meanwhile */

#include "unix.h"
#include <sys/ioctl.h>
#include <sys/time.h>

/* Make a server for which connect() waits until accept_waiting(), also on
   Linux, where it only does so if the queue of the server is full. */
static int
new_busy_server (void)
{
  int server = new_server ("server", 0);
#ifndef __CYGWIN__
  CHECK (listen (server, 0) == 0);
  CHECK (connect_to (new_socket (0), "server") == 0);
#endif
  return server;
}

/* Accept the first client that waits. */
static int
accept_waiting (int server)
{
#ifndef __CYGWIN__
  close (accept_one (server));
#endif
  return accept_one (server);
}

/* Call connect() in another thread, and make sure that it waits. */
static pthread_t
start_waiting (struct client *client, int busy_server)
{
  pthread_t thread = start_thread (run_client, client);
  CHECK (readable (busy_server, 10000));
  CHECK (!ends (thread, 100));
  return thread;
}

/* Check that a call of connect() waits for the server, and succeeds then. */
static void
check_connect (int fd, int busy_server)
{
  struct client client = { fd, "server", -1 };
  pthread_t thread = start_waiting (&client, busy_server);
  int accepted = accept_waiting (busy_server);
  CHECK (pthread_join (thread, NULL) == 0 && client.error == 0);
  CHECK (are_connected (fd, accepted));
  CHECK (peer_pid (fd) == getpid () && peer_pid (accepted) == getpid ());
}

/* None of this may wait, or take part in the connection. */
static void
use_waiting (void *arg)
{
  int fd = *(int *) arg, copy = dup (fd), error;
  char c;
  struct stat st;
  socklen_t size = sizeof error;
  int ready = poll_one (fd, POLLIN | POLLOUT, 100);
#ifdef __CYGWIN__
  CHECK (ready == 0);
#else
  CHECK (ready == (POLLOUT | POLLHUP));
#endif
  CHECK (send (fd, "early", 5, MSG_DONTWAIT | MSG_NOSIGNAL) == -1);
  CHECK (recv (fd, &c, 1, MSG_DONTWAIT) == -1);
  CHECK (getsockopt (fd, SOL_SOCKET, SO_ERROR, &error, &size) == 0);
  CHECK (error == 0);
  CHECK (fstat (fd, &st) == 0 && S_ISSOCK (st.st_mode));
  CHECK (copy >= 0 && close (copy) == 0);
}

FIX (use_waiting, 20, "others can use a socket while connect() waits")
{
  int server = new_busy_server (), fd = new_socket (0);
  int polled[2];
  struct client client = { fd, "server", -1 };
  CHECK (pipe (polled) == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      /* This child knows the socket from before connect(), but the other one
	 only from after it. */
      poll_one (fd, POLLIN, 0);
      CHECK (writes (polled[1], "x") && readable (server, 10000));
      use_waiting (&fd);
      _exit (0);
    }
  CHECK (reads (polled[0], "x"));
  pthread_t thread = start_waiting (&client, server);
  use_waiting (&fd);
  CHECK (succeeds (pid) && succeeds (start_child (use_waiting, &fd)));
  CHECK (!ends (thread, 0));
  int accepted = accept_waiting (server);
  CHECK (pthread_join (thread, NULL) == 0 && client.error == 0);
  CHECK (are_connected (fd, accepted));
}

FIX (nonblocking, 20, "a nonblocking connect() and accept() work in one thread")
{
  int server = new_server ("server", 0), fd = new_socket (SOCK_NONBLOCK);
  begin_connect (fd, "server");
#ifdef __CYGWIN__
  use_waiting (&fd);
  CHECK (connect_to (fd, "server") == -1 && errno == EALREADY);
#endif
  int accepted = accept_one (server);
  CHECK (end_connect (fd) == 0);
  CHECK (connect_to (fd, "server") == -1 && errno == EISCONN);
  /* The program mustn't see what the server has sent for the handshake. */
  CHECK (poll_one (fd, POLLIN | POLLOUT, 100) == POLLOUT);
  CHECK (are_connected (fd, accepted));
}

/* Greet some clients, one after another, but let the first one wait. */
struct greeting
{
  int server, clients, delay;
};

static void
greet (void *arg)
{
  struct greeting *greeting = arg;
  sleep_ms (greeting->delay);
  for (int i = 0; i < greeting->clients; i++)
    {
      int fd = accept_one (greeting->server);
      CHECK (writes (fd, "hello") && close (fd) == 0);
    }
}

TEST (poll_input, 20, "after connect(), poll() can wait for input only")
{
  struct greeting greeting = { new_server ("server", 0), 1, 200 };
  int fd = new_socket (SOCK_NONBLOCK);
  begin_connect (fd, "server");
  pid_t pid = start_child (greet, &greeting);
  CHECK (reads (fd, "hello") && at_eof (fd));
  CHECK (succeeds (pid));
}

FIX (repeat, 20, "a program can call connect() until it succeeds")
{
  struct greeting greeting = { new_server ("server", 0), 1, 200 };
  int fd = new_socket (SOCK_NONBLOCK);
  pid_t pid = start_child (greet, &greeting);
  while (connect_to (fd, "server") != 0 && errno != EISCONN)
    {
      CHECK (errno == EINPROGRESS || errno == EALREADY);
      sleep_ms (1);
    }
  CHECK (connect_to (fd, "server") == -1 && errno == EISCONN);
  CHECK (reads (fd, "hello") && at_eof (fd));
  CHECK (succeeds (pid));
}

/* Let this handler interrupt the thread every 100 ms. */
static void
start_alarms (void (*handler) (int), int flags)
{
  set_alarm (handler, flags, 100, 100);
}

FIX (signal, 20, "after a signal, connect() can go on")
{
  int server = new_busy_server (), fd = new_socket (0);
  start_alarms (count_signal, 0);
  CHECK (connect_to (fd, "server") == -1 && errno == EINTR && signals > 0);
  stop_alarm ();
  check_connect (fd, server);

#ifdef __CYGWIN__
  /* On Linux, the first connect() has no effect. */
  fd = new_socket (0);
  start_alarms (count_signal, 0);
  CHECK (connect_to (fd, "server") == -1 && errno == EINTR);
  stop_alarm ();
  CHECK (!poll_one (fd, POLLIN | POLLOUT, 100));
  int accepted = accept_one (server);
  CHECK (end_connect (fd) == 0 && are_connected (fd, accepted));
  CHECK (connect_to (fd, "server") == -1 && errno == EISCONN);
#endif
}

static void *
accept_after_signals (void *server)
{
  while (signals < 3)
    {
      sleep_ms (10);
    }
  return (void *) (long) accept_waiting (*(int *) server);
}

TEST (restart, 20, "connect() goes on by itself after a signal with SA_RESTART")
{
  void *accepted;
  int server = new_busy_server (), fd = new_socket (0);
  pthread_t thread = start_thread (accept_after_signals, &server);
  start_alarms (count_signal, SA_RESTART);
  CHECK (connect_to (fd, "server") == 0);
  stop_alarm ();
  CHECK (pthread_join (thread, &accepted) == 0);
  CHECK (are_connected (fd, (long) accepted));
}

static int polled_fd;

/* This starts while connect() waits, and lets it go on when it's too late to
   get the events from Winsock.  Refusing a connection takes 2 s. */
static void
poll_until_finished (int signal UNUSED)
{
  stop_alarm ();
  poll_one (polled_fd, POLLOUT, 5000);
}

FIX (poll_first, 20, "poll() can notice the result of connect() first")
{
  struct greeting greeting = { new_server ("server", 0), 1, 300 };
  pid_t pid = start_child (greet, &greeting);
  polled_fd = new_socket (0);
  start_alarms (poll_until_finished, SA_RESTART);
  CHECK (connect_to (polled_fd, "server") == 0);
  stop_alarm ();
  CHECK (reads (polled_fd, "hello") && at_eof (polled_fd));
  CHECK (succeeds (pid));

  close (greeting.server);
  polled_fd = new_socket (0);
  start_alarms (poll_until_finished, SA_RESTART);
  CHECK (connect_to (polled_fd, "server") == -1 && errno == ECONNREFUSED);
}

FIX (cancel, 20, "connect() can be called again if its thread was cancelled")
{
  int server = new_busy_server (), fd = new_socket (0);
  struct client client = { fd, "server", -1 };
  pthread_t thread = start_waiting (&client, server);
  CHECK (pthread_cancel (thread) == 0);
  CHECK (ends (thread, 10000));
  CHECK (client.error == -1);
  check_connect (fd, server);
}

static void
jump_out_of_connect (int fd)
{
  if (sigsetjmp (jump_target, 1) == 0)
    {
      start_alarms (jump, 0);
      connect_to (fd, "server");
      CHECK (!"connect() waits");
    }
  stop_alarm ();
}

FIX (jump, 20, "connect() can be called again after siglongjmp()")
{
  int server = new_busy_server (), fd = new_socket (0);
  jump_out_of_connect (fd);
  check_connect (fd, server);
}

/* Return the error of a nonblocking connect() after it has finished. */
static int
nonblocking_error (int fd, const char *path)
{
  if (connect_to (fd, path) == 0)
    {
      return 0;
    }
  return errno == EINPROGRESS ? end_connect (fd) : errno;
}

FIX (failure, 30, "connect() can be called again after it failed")
{
  int fd = new_socket (0), nonblocking = new_socket (SOCK_NONBLOCK);
  close (new_server ("server", 0));
  CHECK (nonblocking_error (nonblocking, "server") == ECONNREFUSED);
  CHECK (connect_to (fd, "server") == -1 && errno == ECONNREFUSED);
  CHECK (send (fd, "x", 1, MSG_NOSIGNAL) == -1);
  CHECK (unlink ("server") == 0);

  int copy = dup (nonblocking), started[2];
  CHECK (pipe (started) == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      /* These are from before the second attempt, but belong to it, too. */
      CHECK (reads (started[0], "x") && reads (nonblocking, "child"));
      CHECK (peer_pid (nonblocking) == getppid ());
      _exit (0);
    }
  int server = new_server ("server", 0);
  begin_connect (nonblocking, "server");
  CHECK (writes (started[1], "x"));
#ifdef __CYGWIN__
  CHECK (!poll_one (nonblocking, POLLIN | POLLOUT, 100));
  CHECK (!poll_one (copy, POLLIN | POLLOUT, 100));
#endif
  int accepted = accept_one (server);
  CHECK (writes (accepted, "child") && succeeds (pid));
  CHECK (end_connect (nonblocking) == 0);
  CHECK (peer_pid (copy) == getpid () && are_connected (copy, accepted));

  CHECK (are_connected (fd, connect_and_accept (fd, server, "server")));
}

FIX (copies, 20, "it doesn't matter when a descriptor was duplicated")
{
  int server = new_server ("server", 0), fd = new_socket (0);
  int before = dup (fd), accepted = connect_and_accept (fd, server, "server");
  int copies[] = { before, fd, dup (fd), dup (before) };
  for (int i = 0; i < 4; i++)
    {
      CHECK (peer_pid (copies[i]) == getpid ());
      CHECK (connect_to (copies[i], "server") == -1 && errno == EISCONN);
      CHECK (are_connected (copies[i], accepted));
    }
}

RARE (shutdown_copy, 60, "shutdown() works on a duplicate from any time")
{
  int server = new_server ("server", 0);
  for (int i = 0; i < 40; i++)
    {
      struct client client = { new_socket (0), "server", -1 };
      int before = dup (client.fd);
      pthread_t thread = start_thread (run_client, &client);
      CHECK (readable (server, 10000));
      int during = dup (client.fd), accepted = accept_one (server);
      CHECK (pthread_join (thread, NULL) == 0 && client.error == 0);
      int copies[] = { before, during, dup (client.fd), client.fd };
      int fd = copies[i % 4];
      /* On Cygwin, the first one doesn't know the name. */
      CHECK (has_name (getpeername, fd, "server") || fd == before);
      CHECK (shutdown (fd, SHUT_WR) == 0 && at_eof (accepted));
      CHECK (send (fd, "x", 1, MSG_NOSIGNAL) == -1 && errno == EPIPE);
    }
}

FIX (child, 20, "a child can call connect() for its parent")
{
  int server = new_server ("server", 0), fd = new_socket (0);
  int copy = dup (fd);
  pid_t parent = getpid (), pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (connect_to (fd, "server") == 0);
      CHECK (peer_pid (fd) == parent && peer_pid (copy) == parent);
      CHECK (reads (fd, "child") && writes (copy, "hello"));
      _exit (0);
    }
  int accepted = accept_one (server);
  CHECK (peer_pid (accepted) == pid);
  CHECK (writes (accepted, "child") && succeeds (pid));
  CHECK (reads (accepted, "hello"));
  CHECK (connect_to (fd, "server") == -1 && errno == EISCONN);
  CHECK (peer_pid (fd) == parent && peer_pid (copy) == parent);
  CHECK (are_connected (fd, accepted) && are_connected (copy, accepted));
  close (accepted);
  CHECK (at_eof (fd));
}

FIX (child_ends, 20, "a child can call connect() and end before accept()")
{
  char c;
  int server = new_server ("server", 0), fd = new_socket (SOCK_NONBLOCK);
  int copy = dup (fd);
  CHECK (recv (copy, &c, 1, MSG_DONTWAIT) == -1 && errno == EINVAL);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      begin_connect (fd, "server");
      _exit (0);
    }
  CHECK (succeeds (pid));
  CHECK (recv (copy, &c, 1, MSG_DONTWAIT) == -1 && errno == EAGAIN);
  close (fd);
  int accepted = accept_one (server);
  CHECK (peer_pid (accepted) == pid);
  CHECK (end_connect (copy) == 0 && peer_pid (copy) == getpid ());
  CHECK (are_connected (copy, accepted));
}

static void *
poll_until_connected (void *fd)
{
  while (!writable (*(int *) fd, 0))
    {
    }
  return NULL;
}

RARE (child_helped, 30, "a server knows its client if others help that connect")
{
  int server = new_server ("server", 0);
  for (int i = 0; i < 40; i++)
    {
      int fd = new_socket (0);
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  _exit (connect_to (fd, "server"));
	}
      pthread_t thread = start_thread (poll_until_connected, &fd);
      int accepted = accept_one (server);
      CHECK (peer_pid (accepted) == pid);
      CHECK (pthread_join (thread, NULL) == 0 && succeeds (pid));
      CHECK (are_connected (fd, accepted));
      close (fd);
      close (accepted);
    }
}

/* Start a child that calls connect(), and kill it while it waits. */
static void
kill_client (int fd, int server)
{
  int status;
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      connect_to (fd, "server");
      pause ();
    }
  CHECK (readable (server, 10000));
  sleep_ms (50);
  CHECK (kill (pid, SIGKILL) == 0 && waitpid (pid, &status, 0) == pid);
  CHECK (WIFSIGNALED (status));
}

FIX (killed, 20, "a client can be killed while it is in connect()")
{
  char c;
  int server = new_server ("server", 0), fd = new_socket (0);
  int client = new_socket (SOCK_CLOEXEC);
  /* If the parent has the socket, too, it can go on. */
  kill_client (fd, server);
  int accepted = accept_one (server);
  CHECK (end_connect (fd) == 0 && are_connected (fd, accepted));

  kill_client (client, server);
  close (client);
  accepted = accept (server, NULL, NULL);
  CHECK (accepted < 0 ? errno == ECONNABORTED : read (accepted, &c, 1) <= 0);
  CHECK (reaches ("server", server));
}

FIX (child_fails, 20, "recv() doesn't wait if a child couldn't connect")
{
  char c;
  int fd = new_socket (SOCK_NONBLOCK);
  close (new_server ("server", 0));
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
#ifdef __CYGWIN__
      /* This takes 2 s, so it mustn't wait for that. */
      CHECK (connect_to (fd, "server") == -1 && errno == EINPROGRESS);
      CHECK (end_connect (fd) == ECONNREFUSED);
#else
      CHECK (connect_to (fd, "server") == -1 && errno == ECONNREFUSED);
#endif
      _exit (0);
    }
  CHECK (succeeds (pid));
  set_nonblocking (fd, false);
  CHECK (recv (fd, &c, 1, 0) == -1 && errno == EINVAL);
}

static void *
receive_nothing (void *fd)
{
  char c;
  CHECK (recv (*(int *) fd, &c, 1, 0) == 0);
  return NULL;
}

FIX (child_shutdown, 20, "shutdown() works if a child has connected the socket")
{
  char c;
  int server = new_server ("server", 0), fd = new_socket (0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      _exit (connect_to (fd, "server") != 0);
    }
  int accepted = accept_one (server);
  CHECK (succeeds (pid));
  pthread_t thread = start_thread (receive_nothing, &fd);
  CHECK (!ends (thread, 100));
  CHECK (shutdown (fd, SHUT_RD) == 0);
  CHECK (pthread_join (thread, NULL) == 0);
  CHECK (recv (fd, &c, 1, 0) == 0);
  CHECK (writes (fd, "hello") && reads (accepted, "hello"));
}

FIX (children_wait, 20, "children can use a socket that is about to connect")
{
  enum { CHILDREN = 4 };
  pid_t pids[CHILDREN], parent = getpid ();
  int server = new_busy_server (), fd = new_socket (0);
  struct client client = { fd, "server", -1 };
  pthread_t thread = start_waiting (&client, server);
  for (int i = 0; i < CHILDREN; i++)
    {
      pids[i] = fork ();
      CHECK (pids[i] >= 0);
      if (pids[i] == 0)
	{
	  /* On Linux, there is a hangup until it's connected. */
	  while (poll_one (fd, POLLIN, 0) & POLLHUP)
	    {
	      sleep_ms (1);
	    }
	  CHECK (reads (fd, "x") && peer_pid (fd) == parent);
	  CHECK (writes (fd, "y"));
	  _exit (0);
	}
    }
  sleep_ms (100);
  int accepted = accept_waiting (server);
  for (int i = 0; i < CHILDREN; i++)
    {
      CHECK (writes (accepted, "x") && reads (accepted, "y"));
    }
  for (int i = 0; i < CHILDREN; i++)
    {
      CHECK (succeeds (pids[i]));
    }
  CHECK (pthread_join (thread, NULL) == 0 && client.error == 0);
  CHECK (are_connected (fd, accepted));
}

TEST (exec, 20, "another program can go on with connecting")
{
  int server = new_server ("server", 0), fd = new_socket (SOCK_NONBLOCK);
  begin_connect (fd, "server");
  set_nonblocking (fd, false);
  pid_t pid = start_child (run_cat, &fd);
  close (fd);
  sleep_ms (200);
  int accepted = accept_one (server);
  CHECK (writes (accepted, "hello") && reads (accepted, "hello"));
  CHECK (shutdown (accepted, SHUT_WR) == 0 && at_eof (accepted));
  CHECK (succeeds (pid));
}

RARE (both, 40, "two processes can call connect() for a socket at once")
{
  enum { COUNT = 40 };
  struct greeting greeting = { new_server ("server", 0), COUNT, 0 };
  pid_t server = start_child (greet, &greeting);
  for (int i = 0; i < COUNT; i++)
    {
      int fd = new_socket (0);
      double at = now () + 20;
      pid_t pid = fork ();
      CHECK (pid >= 0);
      while (now () < at)
	{
	}
      CHECK (connect_to (fd, "server") == 0 || errno == EISCONN);
      if (pid == 0)
	{
	  _exit (0);
	}
      CHECK (reads (fd, "hello") && at_eof (fd));
      CHECK (succeeds (pid));
      close (fd);
    }
  CHECK (succeeds (server));
}

FIX (server_connects, 20, "a server is still one if it calls connect()")
{
  int server = new_server ("server", 0);
  int other = new_server ("other", 0);
  CHECK (connect_to (server, "other") == -1);
#ifdef __CYGWIN__
  CHECK (errno == EISCONN);
#else
  CHECK (errno == EINVAL);
#endif
  CHECK (reaches ("server", server) && reaches ("other", other));
}

FIX (another_server, 20, "a socket stays with the first server")
{
  int server = new_server ("server", 0), other = new_server ("other", 0);
  int fd = new_socket (SOCK_NONBLOCK);
  begin_connect (fd, "server");
  for (int i = 0; i < 2; i++)
    {
      CHECK (connect_to (fd, "other") == -1);
      CHECK (errno == EISCONN || errno == EALREADY);
      CHECK (connect_to (fd, "missing") == -1 && errno == ENOENT);
      CHECK (has_name (getpeername, fd, "server"));
      if (i == 0)
	{
	  int accepted = accept_one (server);
	  CHECK (end_connect (fd) == 0 && are_connected (fd, accepted));
	}
    }
  CHECK (!readable (other, 0));
}

/* Look for the events of a socket all the time.  poll() finishes connect(),
   if it is the first one that can. */
static void *
keep_polling (void *fd)
{
  for (;;)
    {
      struct pollfd p = { *(volatile int *) fd, POLLIN | POLLOUT, 0 };
      poll (&p, 1, 0);
    }
  return NULL;
}

RARE (polled, 30, "connect() works while other threads poll the socket")
{
  enum { COUNT = 100 };
  struct greeting greeting = { new_server ("server", 0), COUNT, 0 };
  static volatile int fd = -1;
  pid_t pid = start_child (greet, &greeting);
  start_thread (keep_polling, (void *) &fd);
  start_thread (keep_polling, (void *) &fd);
  for (int i = 0; i < COUNT; i++)
    {
      fd = new_socket (0);
      /* The server closes the connection at once. */
      CHECK (connect_to (fd, "server") == 0);
      CHECK (reads (fd, "hello") && at_eof (fd));
      close (fd);
    }
  CHECK (succeeds (pid));
}

RARE (close_copy, 30, "connect() isn't lost if a thread closes a duplicate")
{
  enum { COUNT = 100 };
  struct greeting greeting = { new_server ("server", 0), COUNT, 0 };
  static volatile int copy = -1;
  pid_t pid = start_child (greet, &greeting);
  start_thread (keep_polling, (void *) &copy);
  for (int i = 0; i < COUNT; i++)
    {
      int fd = new_socket (SOCK_NONBLOCK);
      copy = dup (fd);
      begin_connect (fd, "server");
      spin_ms (rand () % 100 / 200.0);
      close (copy);
      CHECK (end_connect (fd) == 0);
      CHECK (reads (fd, "hello") && at_eof (fd));
      close (fd);
    }
  CHECK (succeeds (pid));
}

enum { CLIENT_THREADS = 8, CONNECTIONS = 30 };

static void *
greet_all (void *server)
{
  struct greeting greeting = { *(int *) server, INT_MAX, 0 };
  greet (&greeting);
  return NULL;
}

static void *
connect_often (void *nonblocking)
{
  for (int i = 0; i < CONNECTIONS; i++)
    {
      int fd = new_socket (nonblocking ? SOCK_NONBLOCK : 0);
      begin_connect (fd, "server");
      CHECK (i & 1 || end_connect (fd) == 0);
      CHECK (reads (fd, "hello") && at_eof (fd));
      close (fd);
    }
  return NULL;
}

RARE (threads, 40, "threads of one process can connect to each other")
{
  pthread_t threads[CLIENT_THREADS];
  int server = new_server ("server", 0);
  start_thread (greet_all, &server);
  start_thread (greet_all, &server);
  for (int i = 0; i < CLIENT_THREADS; i++)
    {
      threads[i] = start_thread (connect_often, i & 1 ? &server : NULL);
    }
  for (int i = 0; i < CLIENT_THREADS; i++)
    {
      CHECK (pthread_join (threads[i], NULL) == 0);
    }
}

static void *
open_sockets (void *unused UNUSED)
{
  for (;;)
    {
      close (new_socket (0));
    }
  return NULL;
}

TEST (fork, 40, "fork() works while other threads open and close sockets")
{
  start_thread (open_sockets, NULL);
  start_thread (open_sockets, NULL);
  for (int i = 0; i < 50; i++)
    {
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  _exit (close (new_socket (0)) != 0);
	}
      CHECK (succeeds (pid));
    }
}

#ifdef __CYGWIN__

/* On Linux, a thread doesn't notice that another one closes the descriptor. */
FIX (close, 20, "connect() ends if another thread closes the socket")
{
  int server = new_server ("server", 0), fd = new_socket (0);
  struct client client = { fd, "server", -1 };
  pthread_t thread = start_waiting (&client, server);
  int copy = dup (fd);
  CHECK (close (fd) == 0);
  CHECK (ends (thread, 10000));
  CHECK (client.error == ECONNRESET);

  /* The connection isn't lost. */
  int accepted = accept_one (server);
  CHECK (end_connect (copy) == 0 && are_connected (copy, accepted));
  close (copy);
  CHECK (at_eof (accepted) && reaches ("server", server));
}

static void *
accept_after_100_ms (void *server)
{
  sleep_ms (100);
  accept_one (*(int *) server);
  return NULL;
}

RARE (child_soon, 60, "a parent notices soon that its child has connected")
{
  enum { COUNT = 20 };
  int server = new_server ("server", 0), late = 0;
  for (int i = 0; i < COUNT; i++)
    {
      int fd = new_socket (0);
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  _exit (connect_to (fd, "server") != 0);
	}
      pthread_t thread = start_thread (accept_after_100_ms, &server);
      double begin = now ();
      CHECK (writable (fd, 10000));
      /* poll() looks once per second even if nothing wakes it up. */
      late += now () - begin > 700;
      CHECK (pthread_join (thread, NULL) == 0 && succeeds (pid));
      close (fd);
    }
  CHECK (late < COUNT / 2);
}

/* Accept and close all connections that wait.  accept() can fail, because
   nobody is there anymore. */
static void
drop_waiting (int server)
{
  while (readable (server, 0))
    {
      close (accept (server, NULL, NULL));
    }
}

FIX (handles, 30, "connect() leaves no handles open if it doesn't return")
{
  int server = new_server ("server", 0);
  int before = 0;
  for (int i = 0; i < 15; i++)
    {
      int fd = new_socket (0);
      struct client client = { new_socket (0), "server", -1 };
      if (i == 5)
	{
	  before = count_handles ();
	}
      jump_out_of_connect (fd);
      close (fd);
      drop_waiting (server);
      pthread_t thread = start_waiting (&client, server);
      CHECK (pthread_cancel (thread) == 0 && ends (thread, 10000));
      close (client.fd);
      drop_waiting (server);
    }
  CHECK (count_handles () < before + 10);
}

TEST (async, 20, "with FIOASYNC, connect() doesn't succeed too early")
{
  int on = 1, fd = new_socket (SOCK_NONBLOCK);
  new_server ("server", 0);
  CHECK (ioctl (fd, FIOASYNC, &on) == 0);
  CHECK (connect_to (fd, "server") == -1 && errno == EINPROGRESS);
  CHECK (connect_to (fd, "server") == -1);
  CHECK (errno == EALREADY || errno == EISCONN);
}

/* Some programs do this, e.g. postfix, because they need a connect() that
   doesn't wait. */
TEST (no_credentials, 20, "connect() doesn't wait without SO_PEERCRED")
{
  int server = new_server ("server", 0), fd = new_socket (0);
  close (server);
  CHECK (unlink ("server") == 0);
  server = new_socket (0);
  CHECK (setsockopt (server, SOL_SOCKET, SO_PEERCRED, NULL, 0) == 0);
  CHECK (with_path (bind, server, "server") == 0 && listen (server, 1) == 0);
  CHECK (setsockopt (fd, SOL_SOCKET, SO_PEERCRED, NULL, 0) == 0);
  CHECK (connect_to (fd, "server") == 0);
  CHECK (writes (fd, "early"));
  int accepted = accept_one (server);
  CHECK (reads (accepted, "early") && are_connected (fd, accepted));
  CHECK (peer_pid (fd) == -1 && errno == ENOTSUP);
  CHECK (peer_pid (accepted) == -1 && errno == ENOTSUP);
}

#endif
