/* inet-threads.c: what happens if several threads or processes use the same
   TCP or UDP socket */

#include "socket.h"
#include <sys/mman.h>

static void *
send_much (void *fd)
{
  while (send (*(int *) fd, "much", 4, MSG_NOSIGNAL) == 4)
    {
    }
  CHECK (errno == EPIPE);
  return NULL;
}

FIX (shutdown_send, 30, "send() ends if another thread calls shutdown()")
{
  for (int i = 0; i < 4; i++)
    {
      int pair[2];
      connect_pair (pair, 16384);
      fill (pair[0]);
      pthread_t thread = start_thread (send_much, &pair[0]);
      CHECK (!ends (thread, 75));
      CHECK (shutdown (pair[0], i & 1 ? SHUT_WR : SHUT_RDWR) == 0);
      CHECK (ends (thread, 1000));
      close (pair[0]);
      close (pair[1]);
    }
}

/* ---- One thread closes a socket that another one waits for ---- */

#ifdef __CYGWIN__
/* On Linux, the system call of the other thread just goes on. */

/* Close a socket, and check that a thread that waits for it ends then.  Windows
   gives the values of closed handles to new objects, so open some at once, and
   check that they work.  Return how many milliseconds the thread took. */
static double
close_while_used (int fd, pthread_t thread)
{
  int pipes[10][2], pair[2];

  /* Official DLLs look around every 50 ms, so close it in between. */
  CHECK (!ends (thread, 75));
  double begin = now ();
  CHECK (close (fd) == 0);
  for (int i = 0; i < 10; i++)
    {
      CHECK (pipe (pipes[i]) == 0);
    }
  connect_pair (pair, 0);
  CHECK (ends (thread, SOON));
  double took = now () - begin;
  check_connected (pair);
  for (int i = 0; i < 10; i++)
    {
      close (pipes[i][0]);
      close (pipes[i][1]);
    }
  close (pair[0]);
  close (pair[1]);
  return took;
}

/* What check_closing() and its thread share */
static struct
{
  ssize_t (*call) (int);
  int fd, error;
} waiting;

static void *
wait_in_call (void *unused UNUSED)
{
  CHECK (FAILS (waiting.call (waiting.fd), waiting.error));
  return NULL;
}

/* Close a socket while a thread waits in call(fd), which has to fail then. */
static void
check_closing (ssize_t (*call) (int), int fd, int error)
{
  waiting.call = call;
  waiting.fd = fd;
  waiting.error = error;
  close_while_used (fd, start_thread (wait_in_call, NULL));
}

static ssize_t
accept_client (int fd)
{
  return accept (fd, NULL, NULL);
}

static ssize_t
connect_socket (int fd)
{
  return connect_to_server (fd);
}

FIX (close_recv, 30, "recv() ends if another thread closes the socket")
{
  for (int i = 0; i < 5; i++)
    {
      int pair[2];
      connect_pair (pair, 0);
      check_closing (receive_byte, pair[0], EINVAL);
      CHECK (drain (pair[1]) == 0);
      close (pair[1]);
    }
}

FIX (close_recv_udp, 30, "recv() on a UDP socket ends if another closes it")
{
  for (int i = 0; i < 5; i++)
    {
      check_closing (receive_byte, new_server (SOCK_DGRAM), EINVAL);
    }
}

FIX (close_send, 30, "send() ends if another thread closes the full socket")
{
  for (int i = 0; i < 5; i++)
    {
      int pair[2];
      connect_pair (pair, 16384);
      size_t sent = fill (pair[0]);
      check_closing (send_byte, pair[0], EINVAL);
      CHECK (drain (pair[1]) == sent);
      close (pair[1]);
    }
}

FIX (close_accept, 30, "accept() ends if another thread closes the listener")
{
  for (int i = 0; i < 5; i++)
    {
      check_closing (accept_client, new_listener (1), EINVAL);
    }
}

RARE (close_connect, 30, "connect() ends if another thread closes the socket")
{
  for (int i = 0; i < 3; i++)
    {
      int listener = new_listener (0);
      fill_queue ();
      check_closing (connect_socket, new_socket (SOCK_STREAM), ECONNRESET);
      close (listener);
    }
}

/* Give a socket a number that isn't used again soon.  Otherwise poll() goes on
   with whatever gets it. */
static int
renumber (int fd)
{
  int new = fcntl (fd, F_DUPFD, 50);
  CHECK (new >= 0);
  close (fd);
  return new;
}

/* What the tests of poll() and their threads share */
static struct pollfd polled[2];

static void *
wait_in_poll (void *unused UNUSED)
{
  CHECK (poll (polled, 2, -1) == 1);
  return NULL;
}

FIX (close_poll, 30, "poll() tells which socket another thread closed")
{
  int idle[2], pair[2];
  double fastest = SOON;
  connect_pair (idle, 0);
  for (int i = 0; i < 5; i++)
    {
      connect_pair (pair, 0);
      pair[0] = renumber (pair[0]);
      polled[0] = (struct pollfd) { pair[0], POLLIN, 0 };
      polled[1] = (struct pollfd) { idle[0], POLLIN, 0 };
      double took = close_while_used (pair[0],
				      start_thread (wait_in_poll, NULL));
      fastest = took < fastest ? took : fastest;
      CHECK (polled[0].revents == POLLNVAL && polled[1].revents == 0);
      close (pair[1]);
    }
  /* It doesn't just look at them once per second. */
  CHECK (fastest < 700);
}

static void *
wait_in_select (void *fd)
{
  fd_set set;
  FD_ZERO (&set);
  FD_SET (*(int *) fd, &set);
  CHECK (FAILS (select (*(int *) fd + 1, &set, NULL, NULL, NULL), EBADF));
  return NULL;
}

FIX (close_select, 30, "select() fails if another thread closes the socket")
{
  for (int i = 0; i < 5; i++)
    {
      int fd = renumber (new_server (SOCK_DGRAM));
      close_while_used (fd, start_thread (wait_in_select, &fd));
    }
}

FIX (replace_poll, 30, "poll() goes on with the new socket after dup2()")
{
  int old[2], idle[2], new[2];
  connect_pair (idle, 0);
  for (int i = 0; i < 5; i++)
    {
      connect_pair (old, 0);
      connect_pair (new, 0);
      polled[0] = (struct pollfd) { old[0], POLLIN, 0 };
      polled[1] = (struct pollfd) { idle[0], POLLIN, 0 };
      pthread_t thread = start_thread (wait_in_poll, NULL);
      CHECK (!ends (thread, 75));
      CHECK (dup2 (new[0], old[0]) == old[0]);
      CHECK (!ends (thread, 75));
      CHECK (send_byte (new[1]) == 1);
      CHECK (ends (thread, SOON));
      CHECK (polled[0].revents == POLLIN && polled[1].revents == 0);
      for (int j = 0; j < 2; j++)
	{
	  close (old[j]);
	  close (new[j]);
	}
    }
}

/* What close_used() keeps closing and opening again, while threads use it */
static volatile int used;

/* How often each thread has made its calls */
static volatile long rounds[5];

static void *
use_socket (void *number)
{
  int n = (intptr_t) number;
  char data[200] = "";
  struct sockaddr_in name;
  socklen_t size = sizeof name;

  for (;; rounds[n]++)
    {
      struct pollfd p = { used, POLLIN, 0 };
      switch (n)
	{
	case 0:
	  recv (used, data, sizeof data, 0);
	  break;
	case 1:
	  poll (&p, 1, 1);
	  break;
	case 2:
	  send_segments (used, data, sizeof data);
	  break;
	case 3:
	  shutdown (used, SHUT_RD);
	  break;
	case 4:
	  getsockname (used, (struct sockaddr *) &name, &size);
	  fcntl (used, F_SETFD, 0);
	  break;
	}
    }
  return NULL;
}

FIX (close_used, 30, "threads can use a socket that is closed all the time")
{
  int sink = new_server (SOCK_DGRAM);
  struct sockaddr_in to_sink = server;
  long before[5];

  for (intptr_t i = 0; i < 5; i++)
    {
      start_thread (use_socket, (void *) i);
    }
  double end = now () + 3000;
  for (int i = 0; now () < end; i++)
    {
      used = renumber (new_socket (SOCK_DGRAM));
      spin_ms (i % 10 / 50.);
      CHECK (close (used) == 0);
      /* This one often gets the same handle, but no thread may use it. */
      int new = new_server (SOCK_DGRAM);
      CHECK (connect_to_server (new) == 0);
      check_transfer (new, new);
      close (new);
      server = to_sink;
    }
  /* None of the threads hangs. */
  memcpy (before, (long *) rounds, sizeof before);
  end = now () + SOON;
  for (int i = 0; i < 5; i++)
    {
      while (rounds[i] == before[i])
	{
	  CHECK (now () < end);
	  used = renumber (new_socket (SOCK_DGRAM));
	  close (used);
	}
    }
  close (sink);
}
#endif /* __CYGWIN__ */

/* ---- Several threads or processes look at the same socket ---- */

/* The sockets of the test, for its threads */
static int shared[2];

/* Whether shared[0] should get a byte.  A child can see this, too. */
static volatile bool *wanted;

/* Send a byte to shared[0] up to 0.2 ms after it is wanted, then look for
   events of shared[0].  Winsock tells each event only once, so this takes it
   away from others. */
static void
send_and_look (void *unused UNUSED)
{
  for (int i = 0; ; )
    {
      if (*wanted)
	{
	  *wanted = false;
	  spin_ms (i++ % 20 / 100.);
	  CHECK (send_byte (shared[1]) == 1);
	  writable (shared[0], 0);
	}
    }
}

static void *
send_and_look_in_thread (void *unused)
{
  send_and_look (unused);
  return NULL;
}

/* Check that poll() always notices when something arrives at shared[0], which
   is one of these descriptors.
   child: whether another process sends and looks, instead of a thread */
static void
check_noticing (struct pollfd *p, int count, bool child, int rounds)
{
  int slow = 0;
  double end = now () + 10000;	/* Do less on a busy machine. */
  wanted = mmap (NULL, sizeof *wanted, PROT_READ | PROT_WRITE,
		 MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  CHECK (wanted != MAP_FAILED);
  if (child)
    {
      start_child (send_and_look, NULL);
    }
  else
    {
      start_thread (send_and_look_in_thread, NULL);
    }
  for (int i = 0; i < rounds && now () < end; i++)
    {
      double begin = now ();
      *wanted = true;
      CHECK (poll (p, count, SOON) == 1);
      CHECK (receive_byte (shared[0]) == 1);
      /* If it misses one, it only looks again after a second.  But a busy
	 machine can stand still, too. */
      slow += now () - begin > 700;
      CHECK (slow < 5);
    }
}

/* poll() looks at the last socket first.  While it looks at the others, it
   doesn't wait yet for events of that one, and could miss them. */
static void
check_noticing_among_others (bool child)
{
  struct pollfd p[41];
  for (int i = 0; i < 40; i++)
    {
      p[i] = (struct pollfd) { new_socket (SOCK_DGRAM), POLLIN, 0 };
    }
  connect_pair (shared, 0);
  p[40] = (struct pollfd) { shared[0], POLLIN, 0 };
  check_noticing (p, 41, child, 1000);
}

RARE (events_thread, 30, "poll() misses nothing if another thread polls, too")
{
  check_noticing_among_others (false);
}

RARE (events_process, 30, "poll() misses nothing if another process polls, too")
{
  check_noticing_among_others (true);
}

static volatile int copy;

static void *
poll_copy (void *unused UNUSED)
{
  for (;;)
    {
      poll_one (copy, POLLOUT, 0);
    }
  return NULL;
}

static void *
keep_closing_copy (void *unused UNUSED)
{
  for (int i = 0; ; i++)
    {
      copy = dup (shared[0]);
      spin_ms (i % 20 / 500.);
      close (copy);
    }
  return NULL;
}

RARE (events_close, 30, "poll() misses nothing if a duplicate is closed")
{
  connect_pair (shared, 0);
  copy = shared[0];
  start_thread (poll_copy, NULL);
  start_thread (keep_closing_copy, NULL);
  struct pollfd p = { shared[0], POLLIN, 0 };
  check_noticing (&p, 1, false, 10000);
}

static void *
receive_shared (void *unused UNUSED)
{
  receive_byte (shared[0]);
  return NULL;
}

static void
close_shared (void *ms)
{
  sleep_ms ((intptr_t) ms);
  close (shared[0]);
}

TEST (close_in_child, 30, "recv() goes on waiting if a child closes its copy")
{
  struct timeval timeout = { 1, 0 };
  pid_t children[5];
  char c;

  connect_pair (shared, 0);
  set_option (shared[0], SO_RCVTIMEO, &timeout, sizeof timeout);
  for (intptr_t i = 0; i < 5; i++)
    {
      children[i] = start_child (close_shared, (void *) (100 * i));
    }
  double begin = now ();
  CHECK (FAILS (recv (shared[0], &c, 1, 0), EAGAIN));
  CHECK (now () - begin > 995);
  for (int i = 0; i < 5; i++)
    {
      CHECK (succeeds (children[i]));
    }
  check_connected (shared);
}

#ifdef __CYGWIN__
static void
close_completely (void *unused UNUSED)
{
  close (dup (shared[1]));	/* The first time, Winsock opens some. */
  int before = count_handles ();
  close (shared[0]);
  /* These were the socket, its event and its mutex. */
  CHECK (count_handles () <= before - 3);
}

TEST (close_handles, 30, "a child can close a socket that its parent waits for")
{
  connect_pair (shared, 0);
  pthread_t thread = start_thread (receive_shared, NULL);
  CHECK (!ends (thread, 100));
  CHECK (succeeds (start_child (close_completely, NULL)));
  CHECK (send_byte (shared[1]) == 1);
  CHECK (ends (thread, SOON));
}
#endif

/* Fill shared[0] and empty it again until a thread ends. */
static void *
keep_filling (void *unused UNUSED)
{
  static char data[65536];
  for (;;)
    {
      while (send (shared[0], data, sizeof data, MSG_DONTWAIT) > 0)
	{
	}
      while (recv (shared[1], data, sizeof data, MSG_DONTWAIT) > 0)
	{
	}
    }
  return NULL;
}

FIX (busy_timeout, 30, "recv() waits long enough if other threads send")
{
  struct timeval timeout = { 1, 0 };
  char c;
  connect_pair (shared, 16384);
  set_option (shared[0], SO_RCVTIMEO, &timeout, sizeof timeout);
  start_thread (keep_filling, NULL);
  double begin = now ();
  CHECK (FAILS (recv (shared[0], &c, 1, 0), EAGAIN));
  CHECK (now () - begin > 995);
}

static void *
send_to_shared0 (void *unused UNUSED)
{
  send_numbers (shared[1], 0);
  CHECK (shutdown (shared[1], SHUT_WR) == 0);
  return NULL;
}

TEST (both_directions, 30, "one thread can send while another one receives")
{
  void *bytes;
  connect_pair (shared, 0);
  make_numbers ();
  pthread_t receivers[] = { start_thread (receive_numbers, &shared[0]),
			    start_thread (receive_numbers, &shared[1]) };
  start_thread (send_to_shared0, NULL);
  send_numbers (shared[0], 0);
  CHECK (shutdown (shared[0], SHUT_WR) == 0);
  for (int i = 0; i < 2; i++)
    {
      CHECK (pthread_join (receivers[i], &bytes) == 0);
      CHECK ((size_t) bytes == sizeof numbers);
    }
}

/* ---- SO_LINGER ---- */

static void *
close_shared0 (void *unused UNUSED)
{
  CHECK (close (shared[0]) == 0);
  return NULL;
}

static void
wait_forever (void *unused UNUSED)
{
  pause ();
}

FIX (linger_others, 20, "other threads can go on while close() lingers")
{
  size_t sent = fill_pair (shared, 60);
  pthread_t thread = start_thread (close_shared0, NULL);
  CHECK (!ends (thread, 200));
  check_not_locked ();
  /* A new child doesn't keep the connection open. */
  start_child (wait_forever, NULL);
  CHECK (drain (shared[1]) == sent);
  CHECK (ends (thread, SOON));
}

FIX (linger_cancel, 20, "a thread can be cancelled while close() lingers")
{
  size_t sent = fill_pair (shared, 60);
  pthread_t thread = start_thread (close_shared0, NULL);
  CHECK (!ends (thread, 200));
  CHECK (pthread_cancel (thread) == 0);
  CHECK (ends (thread, SOON));
  check_not_locked ();
  CHECK (drain (shared[1]) == sent);
}

/* ---- A thread leaves a system call in an unusual way ---- */

static void *
poll_shared (void *unused UNUSED)
{
  poll_one (shared[0], POLLIN, -1);
  return NULL;
}

static void
cancel_and_use (void)
{
  connect_pair (shared, 0);
  for (int i = 0; i < 2; i++)
    {
      pthread_t thread = start_thread (i ? poll_shared : receive_shared, NULL);
      CHECK (!ends (thread, 10));
      CHECK (pthread_cancel (thread) == 0);
      CHECK (ends (thread, SOON));
      check_connected (shared);
    }
  close (shared[0]);
  close (shared[1]);
}

TEST (cancel, 30, "a socket works after a thread that used it was cancelled")
{
  repeat (cancel_and_use);
}

static void
jump_and_use (void)
{
  connect_pair (shared, 0);
  for (int i = 0; i < 2; i++)
    {
      if (sigsetjmp (jump_target, 1) == 0)
	{
	  set_alarm (jump, 0, 10, 10);
	  (i ? poll_shared : receive_shared) (NULL);
	  CHECK (false);
	}
      stop_alarm ();
      check_connected (shared);
    }
  close (shared[0]);
  close (shared[1]);
}

TEST (jump, 30, "a socket works after siglongjmp() out of recv() or poll()")
{
  repeat (jump_and_use);
}

static void *
send_urgent_late (void *unused UNUSED)
{
  sleep_ms (100);
  CHECK (send (shared[1], "!", 1, MSG_OOB) == 1);
  return NULL;
}

TEST (jump_urgent, 30, "a socket works after siglongjmp() because of SIGURG")
{
  char c;
  connect_pair (shared, 0);
  CHECK (fcntl (shared[0], F_SETOWN, getpid ()) == 0);
  signal (SIGURG, jump);
  if (sigsetjmp (jump_target, 1) == 0)
    {
      start_thread (send_urgent_late, NULL);
      poll_shared (NULL);
      CHECK (false);
    }
  CHECK (poll_one (shared[0], POLLPRI, SOON) == POLLPRI);
  CHECK (recv (shared[0], &c, 1, MSG_OOB) == 1 && c == '!');
  check_connected (shared);
}

/* Let a child close its copies of the sockets.  The third time, send
   something. */
static void
fork_and_send (int number UNUSED)
{
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      _exit (close (shared[0]) == 0 && close (shared[1]) == 0 ? 0 : FAILED);
    }
  CHECK (succeeds (pid));
  if (++signals == 3)
    {
      CHECK (send_byte (shared[1]) == 1);
    }
}

TEST (fork_in_handler, 30, "recv() goes on after a signal handler has forked")
{
  char c;
  connect_pair (shared, 0);
  set_alarm (fork_and_send, SA_RESTART, 50, 50);
  CHECK (recv (shared[0], &c, 1, 0) == 1 && c == 'x');
  stop_alarm ();
  check_connected (shared);
}

static void
close_in_handler (int number UNUSED)
{
  close (shared[0]);
}

TEST (close_in_handler, 30, "recv() ends if a signal handler closes the socket")
{
  for (int i = 0; i < 2; i++)
    {
      char c;
      connect_pair (shared, 0);
      set_alarm (close_in_handler, i ? SA_RESTART : 0, 100, 100);
      CHECK (recv (shared[0], &c, 1, 0) == -1);
      /* With SA_RESTART, Cygwin says EINVAL. */
      CHECK (i ? errno == EBADF || errno == EINVAL : errno == EINTR);
      stop_alarm ();
      CHECK (drain (shared[1]) == 0);
      close (shared[1]);
    }
}

#ifdef __CYGWIN__
/* If the parent of a program isn't a Cygwin process, exec() keeps the old
   process until the new program ends.  So exec_idle starts this program once
   more, with CreateProcess(), which gets here before main(). */
static void __attribute__ ((constructor))
exec_while_polling (void)
{
  if (getenv ("EXEC_WHILE_POLLING"))
    {
      connect_pair (shared, 0);
      start_thread (poll_shared, NULL);
      sleep_ms (200);
      execlp ("sleep", "sleep", "3", NULL);
      _exit (FAILED);
    }
}

/* Return a time of Windows in milliseconds. */
static double
in_ms (FILETIME time)
{
  return (((uint64_t) time.dwHighDateTime << 32) + time.dwLowDateTime) / 1e4;
}

TEST (exec_idle, 30, "a thread in poll() uses no CPU time after exec()")
{
  char path[MAX_PATH];
  STARTUPINFO startup = { .cb = sizeof startup };
  PROCESS_INFORMATION process;
  FILETIME begin, end, kernel, user;
  DWORD status;

  CHECK (GetModuleFileName (NULL, path, sizeof path));
  CHECK (SetEnvironmentVariable ("EXEC_WHILE_POLLING", "1"));
  CHECK (CreateProcess (path, NULL, NULL, NULL, FALSE, 0, NULL, NULL,
			&startup, &process));
  CHECK (WaitForSingleObject (process.hProcess, INFINITE) == WAIT_OBJECT_0);
  CHECK (GetExitCodeProcess (process.hProcess, &status) && status == 0);
  CHECK (GetProcessTimes (process.hProcess, &begin, &end, &kernel, &user));
  CHECK (in_ms (end) - in_ms (begin) > 3000);
  CHECK (in_ms (kernel) + in_ms (user) < 1000);
}
#endif
