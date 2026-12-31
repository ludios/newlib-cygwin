/* random.c: do random things with descriptors, and print what happens

   For the same seed, this has to print the same on Linux and on Cygwin.
   test-dll compares them.  It finds what nobody has thought of, because it
   combines dup2(), fork(), exec(), locks, poll(), etc. in all orders.

   Usage: random [-v] SEED [COUNT]
	Do this for COUNT seeds, starting with SEED.
	-v	print each step at once, to see where it hangs or crashes

   To make the output the same, it avoids what is different on purpose, or
   what nobody can rely on: see the comments with "Linux". */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

enum
{
  FIRST = 40,		/* the first descriptor that we use */
  SLOTS = 12,		/* how many we use, at most */
  THINGS = 1000,	/* how many pipes etc. one seed can make, at most */
  STEPS = 60,		/* for each seed */
  /* Linux calls a Unix domain socket full if more is unread. */
  FULL = 10000, MOST_WRITES = 8
};

enum kind
{
  PIPE, FIFO, PTY, UNIX_STREAM, UNIX_DGRAM, TCP, FILE_, NULL_, KINDS
};

static const char *const kinds[] =
  { "pipe", "fifo", "pty", "unix", "unix-dgram", "tcp", "file", "null" };

/* A pipe etc.  Each has two sides, for data in both directions.  Of a pipe,
   side 0 is for reading.  Of a pty, it is the master.  A file only has
   side 0. */
struct thing
{
  enum kind kind;
  struct side
  {
    int references;	/* descriptors in all processes */
    int unread, writes;	/* what the other side has written to this one */
    unsigned char next;	/* the next byte that the other side writes */
    bool no_read, no_write;
  } sides[2];
};

/* What all processes know, because only one of them does something, while its
   parents wait */
static struct shared
{
  unsigned long long random;
  int thing_count, step, files;
  struct thing things[THINGS];
} *shared;

/* What each descriptor of this process is, or NULL */
static struct slot { struct thing *thing; int side; } slots[SLOTS];

static bool verbose;
static int depth;		/* how many parents wait for us */
static bool new_step;		/* whether say() has to print the step first */

static int
random_below (int limit)
{
  shared->random = shared->random * 6364136223846793005ULL + 1442695040888963407;
  return (shared->random >> 33) % limit;
}

static bool
chance (int percent)
{
  return random_below (100) < percent;
}

static void __attribute__ ((format (printf, 1, 2)))
say (const char *format, ...)
{
  va_list arguments;
  if (new_step)
    {
      new_step = false;
      printf ("%*s%d. ", 2 * depth, "", shared->step);
    }
  va_start (arguments, format);
  vprintf (format, arguments);
  va_end (arguments);
  if (verbose)
    fflush (stdout);
}

static const char *
error_name (int error)
{
  switch (error)
    {
    case EAGAIN: return "EAGAIN";
    case EBADF: return "EBADF";
    case EINVAL: return "EINVAL";
    case EPIPE: return "EPIPE";
    case ENOTSOCK: return "ENOTSOCK";
    case EACCES: return "EACCES";
    case ESPIPE: return "ESPIPE";
    case ENOTCONN: return "ENOTCONN";
    case ECONNRESET: return "ECONNRESET";
    default: return strerror (error);
    }
}

/* Print a result, or the error if it is negative. */
static void
say_result (long result)
{
  if (result < 0)
    say (" = %s\n", error_name (errno));
  else
    say (" = %ld\n", result);
}

/* This must not happen on either system. */
static void
must (bool condition, const char *what)
{
  if (!condition)
    {
      say ("\n%s failed: %s\n", what, strerror (errno));
      fflush (stdout);
      _exit (1);
    }
}

static struct side *
own_side (int slot)
{
  return &slots[slot].thing->sides[slots[slot].side];
}

static struct side *
other_side (int slot)
{
  return &slots[slot].thing->sides[!slots[slot].side];
}

static bool
is_socket (int slot)
{
  enum kind kind = slots[slot].thing->kind;
  return kind == UNIX_STREAM || kind == UNIX_DGRAM || kind == TCP;
}

static bool
is_pipe (int slot)
{
  enum kind kind = slots[slot].thing->kind;
  return kind == PIPE || kind == FIFO;
}

/* On Cygwin, only one descriptor at a time can read a FIFO.  It takes a moment
   until another one takes over, and poll() doesn't wait for that. */
static bool
is_shared_fifo (int slot)
{
  return slots[slot].thing->kind == FIFO && slots[slot].side == 0
	 && own_side (slot)->references > 1;
}

/* After one side of a pty has been closed, Cygwin and Linux differ in what the
   other one can do. */
static bool
is_half_pty (int slot)
{
  return slots[slot].thing->kind == PTY && other_side (slot)->references == 0;
}

static int
random_slot (bool open)
{
  int slot = random_below (SLOTS);
  for (int i = 0; i < SLOTS; i++, slot = (slot + 1) % SLOTS)
    if (!slots[slot].thing == !open)
      return slot;
  return -1;
}

static int
random_open_slot (void)
{
  return random_slot (true);
}

/* Sockets take a moment to pass something on. */
static void
settle (void)
{
  usleep (1000);
}

static void
occupy (int slot, struct thing *thing, int side)
{
  slots[slot].thing = thing;
  slots[slot].side = side;
  own_side (slot)->references++;
}

/* Forget that a descriptor is open. */
static void
vacate (int slot)
{
  own_side (slot)->references--;
  slots[slot].thing = NULL;
}

/* Before a socket is closed for the last time, read what is left, because it
   depends on the kind what the other side gets otherwise. */
static void
drain (int slot)
{
  char data[FULL];
  struct side *side = own_side (slot);
  if (is_socket (slot) && side->references == 1 && !side->no_read)
    {
      settle ();
      while (recv (FIRST + slot, data, sizeof data, MSG_DONTWAIT) > 0)
	{
	}
      side->unread = side->writes = 0;
    }
}

static void
connect_tcp (int fds[2])
{
  struct sockaddr_in address = { .sin_family = AF_INET };
  struct sockaddr *a = (struct sockaddr *) &address;
  socklen_t length = sizeof address;
  int listener = socket (AF_INET, SOCK_STREAM, 0);
  address.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  must (bind (listener, a, length) == 0, "bind()");
  must (getsockname (listener, a, &length) == 0, "getsockname()");
  must (listen (listener, 1) == 0, "listen()");
  fds[0] = socket (AF_INET, SOCK_STREAM, 0);
  must (connect (fds[0], a, length) == 0, "connect()");
  fds[1] = accept (listener, NULL, NULL);
  must (fds[1] >= 0, "accept()");
  close (listener);
  /* Otherwise, data can wait until the last is acknowledged. */
  for (int i = 0; i < 2; i++)
    must (setsockopt (fds[i], IPPROTO_TCP, TCP_NODELAY, &(int) { 1 },
		      sizeof (int)) == 0, "setsockopt()");
}

static void
open_fifo (int fds[2])
{
  must (mkfifo ("fifo", 0600) == 0, "mkfifo()");
  fds[0] = open ("fifo", O_RDONLY | O_NONBLOCK);
  fds[1] = open ("fifo", O_WRONLY);
  must (fds[0] >= 0 && fds[1] >= 0, "open()");
  must (fcntl (fds[0], F_SETFL, 0) == 0, "fcntl()");
  must (unlink ("fifo") == 0, "unlink()");
}

static void
open_pty (int fds[2])
{
  struct termios t;
  fds[0] = posix_openpt (O_RDWR | O_NOCTTY);
  must (fds[0] >= 0 && grantpt (fds[0]) == 0 && unlockpt (fds[0]) == 0,
	"posix_openpt()");
  fds[1] = open (ptsname (fds[0]), O_RDWR | O_NOCTTY);
  must (fds[1] >= 0 && tcgetattr (fds[1], &t) == 0, "open()");
  cfmakeraw (&t);
  must (tcsetattr (fds[1], TCSANOW, &t) == 0, "tcsetattr()");
}

static void
do_open (void)
{
  int slot0 = random_slot (false), fds[2] = { -1, -1 };
  char name[20];
  if (slot0 < 0 || shared->thing_count == THINGS)
    return;
  struct thing *thing = &shared->things[shared->thing_count++];
  thing->kind = random_below (KINDS);
  occupy (slot0, thing, 0);
  int slot1 = random_slot (false);
  if (thing->kind < FILE_ && slot1 < 0)
    thing->kind = FILE_;
  switch (thing->kind)
    {
    case PIPE:
      must (pipe (fds) == 0, "pipe()");
      break;
    case FIFO:
      open_fifo (fds);
      break;
    case PTY:
      open_pty (fds);
      break;
    case UNIX_STREAM:
      must (socketpair (AF_UNIX, SOCK_STREAM, 0, fds) == 0, "socketpair()");
      break;
    case UNIX_DGRAM:
      must (socketpair (AF_UNIX, SOCK_DGRAM, 0, fds) == 0, "socketpair()");
      break;
    case TCP:
      connect_tcp (fds);
      break;
    case FILE_:
      /* Two files, so that some descriptors refer to the same */
      snprintf (name, sizeof name, "file%d", random_below (2));
      fds[0] = open (name, O_RDWR | O_CREAT | (chance (30) ? O_APPEND : 0),
		     0600);
      break;
    default:
      fds[0] = open ("/dev/null", O_RDWR);
    }
  must (dup2 (fds[0], FIRST + slot0) == FIRST + slot0, "dup2()");
  close (fds[0]);
  if (fds[1] >= 0)
    {
      occupy (slot1, thing, 1);
      must (dup2 (fds[1], FIRST + slot1) == FIRST + slot1, "dup2()");
      close (fds[1]);
      say ("open %s: %d %d\n", kinds[thing->kind], slot0, slot1);
    }
  else
    say ("open %s: %d\n", kinds[thing->kind], slot0);
}

static void
do_close (void)
{
  int slot = random_below (SLOTS);
  if (slots[slot].thing)
    drain (slot);
  say ("close %d", slot);
  say_result (close (FIRST + slot));
  if (slots[slot].thing)
    vacate (slot);
  settle ();
}

static void
do_dup (void)
{
  int from = random_below (SLOTS), to = random_below (SLOTS), result;
  int flags = chance (30) ? O_CLOEXEC : 0, limit = FIRST + SLOTS;
  bool replaces = slots[from].thing && to != from;
  int how = random_below (3);

  if (how == 0)
    {
      /* The first free descriptor from there on.  There might be none. */
      result = fcntl (FIRST + from, flags ? F_DUPFD_CLOEXEC : F_DUPFD,
		      FIRST + to);
      if (result >= limit)
	{
	  close (result);
	  result = limit;
	}
      say ("%s %d from %d on", flags ? "F_DUPFD_CLOEXEC" : "F_DUPFD", from,
	   to);
      say_result (result < 0 ? result : result - FIRST);
      if (result >= 0 && result < limit)
	occupy (result - FIRST, slots[from].thing, slots[from].side);
      return;
    }
  /* For a closed one, Linux fails with EINVAL. */
  if (how == 2 && from == to && !slots[from].thing)
    return;
  if (replaces && slots[to].thing)
    drain (to);
  if (how == 1)
    {
      say ("dup2 %d %d", from, to);
      result = dup2 (FIRST + from, FIRST + to);
    }
  else
    {
      if (chance (10))
	flags = O_NONBLOCK;	/* dup3() rejects this. */
      say ("dup3 %d %d %s", from, to, flags == O_CLOEXEC ? "O_CLOEXEC"
	   : flags ? "O_NONBLOCK" : "0");
      result = dup3 (FIRST + from, FIRST + to, flags);
    }
  say_result (result < 0 ? result : result - FIRST);
  if (result >= 0 && from != to)
    {
      struct slot source = slots[from];
      if (slots[to].thing)
	vacate (to);
      occupy (to, source.thing, source.side);
    }
  settle ();
}

static void
do_flags (void)
{
  int slot = random_below (SLOTS), fd = FIRST + slot, flags;
  switch (random_below (3))
    {
    case 0:
      flags = chance (50) ? FD_CLOEXEC : 0;
      say ("F_SETFD %d %d", slot, flags);
      say_result (fcntl (fd, F_SETFD, flags));
      break;
    case 1:
      /* On Linux, this also changes the duplicates. */
      flags = fcntl (fd, F_GETFL);
      if (flags >= 0 && own_side (slot)->references == 1)
	{
	  flags ^= O_NONBLOCK;
	  say ("F_SETFL %d %s", slot, flags & O_NONBLOCK ? "nonblocking" : "0");
	  say_result (fcntl (fd, F_SETFL, flags));
	}
      break;
    }
  flags = fcntl (fd, F_GETFD);
  say ("%*sflags %d: %d", 2 * depth, "", slot, flags);
  flags = fcntl (fd, F_GETFL);
  say (flags < 0 ? "" : flags & O_APPEND ? " append" : "");
  say_result (flags < 0 ? flags : flags & O_ACCMODE);
}

static bool
would_block (int slot, int events)
{
  struct pollfd p = { FIRST + slot, events, 0 };
  int flags = fcntl (p.fd, F_GETFL);
  bool ready = is_shared_fifo (slot)
	       && (own_side (slot)->unread || !other_side (slot)->references);
  return !(flags & O_NONBLOCK) && poll (&p, 1, ready ? 10000 : 0) == 0;
}

static void
do_write (void)
{
  static const int sizes[] = { 0, 1, 10, 1000, 4096, 5000 };
  int slot = random_open_slot ();
  int size = sizes[random_below (sizeof sizes / sizeof *sizes)];
  unsigned char data[5000];
  if (slot < 0 || is_half_pty (slot))
    return;
  struct thing *thing = slots[slot].thing;
  struct side *to = other_side (slot);
  bool wrong_side = is_pipe (slot) && slots[slot].side == 0;

  if (thing->kind < FILE_ && !wrong_side)
    {
      /* On Linux, a Unix domain socket knows at once that nobody reads.  On
	 Cygwin, it finds out by the first write(), as with TCP. */
      if (is_socket (slot) && (to->references == 0 || to->no_read))
	return;
      /* Depends on the kind: a datagram without data, or nothing */
      if (size == 0)
	return;
      if (to->unread + size > FULL || to->writes == MOST_WRITES)
	return;
    }
  for (int i = 0; i < size; i++)
    data[i] = to->next + i;
  say ("write %d %d", slot, size);
  if (!wrong_side && would_block (slot, POLLOUT))
    {
      say (" would block\n");
      return;
    }
  ssize_t n = write (FIRST + slot, data, size);
  say_result (n);
  if (n > 0 && thing->kind < FILE_)
    {
      to->next += n;
      to->unread += n;
      to->writes++;
      settle ();
    }
}

static void
do_read (void)
{
  static const int sizes[] = { 1, 100, 4096, FULL };
  static unsigned char data[FULL];
  int slot = random_open_slot (), size = sizes[random_below (4)];
  unsigned sum = 0;
  if (slot < 0 || is_half_pty (slot))
    return;
  struct side *side = own_side (slot);
  /* Don't lose the rest of a datagram. */
  if (slots[slot].thing->kind == UNIX_DGRAM)
    size = FULL;
  say ("read %d %d", slot, size);
  if (would_block (slot, POLLIN))
    {
      say (" would block\n");
      return;
    }
  ssize_t n = read (FIRST + slot, data, size), more;
  int error = errno;
  /* This can be less than there is. */
  while ((slots[slot].thing->kind == PTY || slots[slot].thing->kind == FIFO)
	 && n > 0 && n < size && n < side->unread
	 && (more = read (FIRST + slot, data + n, size - n)) > 0)
    n += more;
  for (ssize_t i = 0; i < n; i++)
    sum = sum * 31 + data[i];
  say (" sum %u", sum);
  errno = error;
  say_result (n);
  if (n > 0 && slots[slot].thing->kind < FILE_)
    {
      side->unread -= n;
      if (side->unread == 0)
	side->writes = 0;
    }
}

static void
do_seek (void)
{
  int slot = random_open_slot ();
  /* Cygwin has a position even for /dev/null. */
  if (slot < 0 || slots[slot].thing->kind == NULL_)
    return;
  int whence = random_below (3), offset = random_below (5000);
  say ("lseek %d %d %d", slot, offset, whence);
  say_result (lseek (FIRST + slot, offset, whence));
}

static void
do_shutdown (void)
{
  int slot = random_open_slot (), how = random_below (3);
  if (slot < 0)
    return;
  struct side *own = own_side (slot), *other = other_side (slot);
  if (is_socket (slot))
    {
      /* What arrives after SHUT_RD, or if the other side has gone, is
	 different for each kind.  With datagrams, everything is.  Linux
	 calls a socket unconnected if both sides have been shut down. */
      if (how != SHUT_WR || other->references == 0
	  || (own->no_write && other->no_write)
	  || slots[slot].thing->kind == UNIX_DGRAM)
	return;
      own->no_write = true;
    }
  say ("shutdown %d %d", slot, how);
  say_result (shutdown (FIRST + slot, how));
  settle ();
}

/* Print what poll() says, as far as Cygwin and Linux should agree. */
static void
say_ready (int slot, int revents)
{
  if (revents == POLLNVAL)
    {
      say (" %d:closed", slot);
      return;
    }
  if (is_half_pty (slot))
    return;
  if (is_pipe (slot))
    {
      /* On Cygwin, a hangup comes after the data, and with a POLLIN.  On
	 Linux, POLLERR comes with a POLLOUT. */
      revents &= ~(own_side (slot)->unread ? POLLHUP : POLLIN);
      revents &= ~(revents & POLLERR ? POLLOUT : 0);
    }
  else
    /* On Cygwin, sockets don't report hangups. */
    revents &= POLLIN | POLLOUT;
  if (revents)
    say (" %d:%s%s%s%s", slot, revents & POLLIN ? "in" : "",
	 revents & POLLHUP ? "hangup" : "", revents & POLLOUT ? "out" : "",
	 revents & POLLERR ? "error" : "");
}

static void
do_poll (void)
{
  struct pollfd p[SLOTS];
  int count = 0;
  for (int i = 0; i < SLOTS; i++)
    if (slots[i].thing ? !is_shared_fifo (i) && chance (80) : chance (5))
      {
	p[count].fd = FIRST + i;
	p[count++].events = (chance (60) ? POLLIN : 0)
			    | (chance (50) ? POLLOUT : 0);
      }
  settle ();
  int result = poll (p, count, 0), ready = 0;
  say ("poll");
  for (int i = 0; i < count; i++)
    {
      ready += p[i].revents != 0;
      if (p[i].revents)
	say_ready (p[i].fd - FIRST, p[i].revents);
    }
  say ("%s\n", result == ready ? "" : " and the wrong count");
}

static void
do_select (void)
{
  fd_set in, out;
  struct timeval none = { 0, 0 };
  int slot = -1;
  FD_ZERO (&in);
  FD_ZERO (&out);
  for (int i = 0; i < SLOTS; i++)
    if (slots[i].thing ? !is_half_pty (i) && !is_shared_fifo (i) : chance (3))
      {
	slot = i;
	/* On Linux, a pipe without readers is ready for reading, too. */
	bool pipe = slots[i].thing && is_pipe (i);
	if (chance (60) && !(pipe && slots[i].side == 1))
	  FD_SET (FIRST + i, &in);
	if (chance (50) && !(pipe && slots[i].side == 0))
	  FD_SET (FIRST + i, &out);
      }
  if (slot < 0)
    return;
  settle ();
  int result = select (FIRST + SLOTS, &in, &out, NULL, &none);
  say ("select");
  if (result >= 0)
    for (int i = 0; i < SLOTS; i++)
      if (FD_ISSET (FIRST + i, &in) || FD_ISSET (FIRST + i, &out))
	say (" %d:%s%s", i, FD_ISSET (FIRST + i, &in) ? "in" : "",
	     FD_ISSET (FIRST + i, &out) ? "out" : "");
  say_result (result);
}

static void
do_lock (void)
{
  static const char *const names[] = { "shared", "exclusive", "unlock" };
  int slot = random_open_slot (), how = random_below (3);
  if (slot < 0 || slots[slot].thing->kind != FILE_)
    return;
  if (chance (60))
    {
      static const int types[] = { LOCK_SH, LOCK_EX, LOCK_UN };
      /* On Cygwin, only the parent of the process that locks a file keeps the
	 lock when that process ends, but no other ancestor. */
      if (depth > 1)
	return;
      say ("flock %d %s", slot, names[how]);
      int result = flock (FIRST + slot, types[how] | LOCK_NB);
      say_result (result);
      /* If a shared lock can't become exclusive, Linux drops it. */
      if (result < 0)
	flock (FIRST + slot, LOCK_UN);
    }
  else
    {
      static const int types[] = { F_RDLCK, F_WRLCK, F_UNLCK };
      struct flock lock = { .l_type = types[how], .l_whence = SEEK_SET,
			    .l_start = random_below (3) * 10,
			    .l_len = random_below (3) * 10 };
      int command = chance (50) ? F_SETLK : F_GETLK;
      if (command == F_GETLK && how == 2)
	return;
      say ("%s %d %s %d+%d", command == F_SETLK ? "F_SETLK" : "F_GETLK", slot,
	   names[how], (int) lock.l_start, (int) lock.l_len);
      int result = fcntl (FIRST + slot, command, &lock);
      if (command == F_GETLK && result == 0)
	say (" %s", lock.l_type == F_UNLCK ? "free" : "locked");
      say_result (result);
    }
}

static void do_steps (int count);

/* Go on in a child process, or start this program again there. */
static void
do_fork (void)
{
  if (depth == 3)
    return;
  bool exec = chance (30);
  say ("%s\n", exec ? "exec" : "fork");
  fflush (stdout);
  pid_t pid = fork ();
  must (pid >= 0, "fork()");
  if (pid == 0)
    {
      depth++;
      if (exec)
	{
	  execl ("/proc/self/exe", "random", "-x", NULL);
	  must (false, "execl()");
	}
      for (int i = 0; i < SLOTS; i++)
	if (slots[i].thing)
	  own_side (i)->references++;
      do_steps (random_below (15) + 1);
      for (int i = 0; i < SLOTS; i++)
	if (slots[i].thing)
	  {
	    drain (i);
	    vacate (i);
	  }
      new_step = false;
      say ("%*sexit\n", 2 * depth, "");
      fflush (stdout);
      _exit (0);
    }
  int status;
  must (waitpid (pid, &status, 0) == pid, "waitpid()");
  must (status == 0, "the child process");
  settle ();
}

/* What the program that do_fork() started sees */
static void
look_after_exec (void)
{
  say ("open:");
  for (int i = 0; i < SLOTS; i++)
    if (fcntl (FIRST + i, F_GETFD) >= 0)
      say (" %d", i);
  say ("\n");
}

static void
do_steps (int count)
{
  static const struct { void (*run) (void); int weight; } actions[] =
    {
      { do_open, 16 }, { do_close, 8 }, { do_dup, 12 }, { do_flags, 6 },
      { do_write, 16 }, { do_read, 14 }, { do_seek, 2 }, { do_shutdown, 3 },
      { do_poll, 12 }, { do_select, 6 }, { do_lock, 12 }, { do_fork, 3 }
    };
  for (int i = 0; i < count && shared->step < STEPS; i++)
    {
      int number = random_below (110), action = 0;
      while (number >= actions[action].weight)
	number -= actions[action++].weight;
      shared->step++;
      new_step = true;
      actions[action].run ();
    }
}

int
main (int argc, char **argv)
{
  char directory[] = "/tmp/random-XXXXXX";
  if (argc == 2 && strcmp (argv[1], "-x") == 0)
    {
      look_after_exec ();
      return 0;
    }
  if (argc > 1 && strcmp (argv[1], "-v") == 0)
    {
      verbose = true;
      argv++;
      argc--;
    }
  if (argc < 2)
    {
      fprintf (stderr, "Usage: random [-v] SEED [COUNT]\n");
      return 2;
    }
#ifdef F_GETPIPE_SZ
  int fds[2];
  must (pipe (fds) == 0, "pipe()");
  if (fcntl (fds[0], F_GETPIPE_SZ) < 65536)
    {
      fprintf (stderr, "This user has too many pipes, so Linux makes small"
	       " ones.  Try another user.\n");
      return 2;
    }
  close (fds[0]);
  close (fds[1]);
#endif
  signal (SIGPIPE, SIG_IGN);
  must (mkdtemp (directory) && chdir (directory) == 0, "mkdtemp()");
  shared = mmap (NULL, sizeof *shared, PROT_READ | PROT_WRITE,
		 MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  must (shared != MAP_FAILED, "mmap()");
  int seed = atoi (argv[1]), count = argc > 2 ? atoi (argv[2]) : 1, bad = 0;
  for (int i = seed; i < seed + count; i++)
    {
      printf ("seed %d\n", i);
      fflush (stdout);
      pid_t pid = fork ();
      must (pid >= 0, "fork()");
      if (pid == 0)
	{
	  memset (shared, 0, sizeof *shared);
	  shared->random = i;
	  unlink ("file0");
	  unlink ("file1");
	  alarm (60);
	  do_steps (STEPS);
	  fflush (stdout);
	  _exit (0);
	}
      int status;
      waitpid (pid, &status, 0);
      if (status != 0)
	{
	  printf ("\nended with status 0x%x\n", status);
	  bad++;
	}
    }
  unlink ("file0");
  unlink ("file1");
  must (chdir ("/") == 0 && rmdir (directory) == 0, "rmdir()");
  return bad > 0;
}
