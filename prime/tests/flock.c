/* flock.c: flock(), the locks of fcntl(), and those of open file descriptions:
   who has them after closing, replacing, forking etc., and who waits */

#include "test.h"
#include "descriptors.h"
#include <spawn.h>
#include <sys/file.h>
#ifdef __CYGWIN__
#include <process.h>
#endif

#ifndef F_OFD_SETLK
/* The Cygwin that the compiler comes with is older than these. */
#define F_OFD_GETLK 15
#define F_OFD_SETLK 16
#define F_OFD_SETLKW 17
#endif

/* The locks of FLOCK and OFD belong to what open() has returned, with all
   duplicates, also in child processes.  Those of POSIX belong to the process,
   and end when it closes any descriptor of the file.  OFD and POSIX exclude
   each other, FLOCK is independent. */
enum { FLOCK, OFD, POSIX, KINDS };

static const char *const kinds[] = { "flock()", "OFD", "POSIX" };

enum { NONE, SHARED, EXCLUSIVE };

static int
open_file (void)
{
  int fd = open ("file", O_RDWR | O_CREAT, 0600);
  CHECK (fd >= 0);
  return fd;
}

/* Lock a range of a file, or unlock it if the strength is NONE, and return
   whether that worked. */
static bool
lock_range (int fd, int kind, int strength, bool wait, off_t start, off_t size)
{
  static const short types[] = { F_UNLCK, F_RDLCK, F_WRLCK };
  static const int operations[] = { LOCK_UN, LOCK_SH, LOCK_EX };
  struct flock range = { .l_type = types[strength], .l_start = start,
			 .l_len = size };
  int res = kind == FLOCK ? flock (fd, operations[strength]
				       | (wait ? 0 : LOCK_NB))
	    : fcntl (fd, kind == OFD ? wait ? F_OFD_SETLKW : F_OFD_SETLK
				     : wait ? F_SETLKW : F_SETLK, &range);
  CHECK (res == 0
	 || (res == -1 && (wait ? errno == EINTR
			   : errno == EAGAIN || errno == EACCES)));
  return res == 0;
}

/* How many bytes most tests lock */
enum { LOCKED = 100 };

static bool
lock (int fd, int kind, int strength)
{
  return lock_range (fd, kind, strength, false, 0, LOCKED);
}

/*** Processes that do what a test tells them ***/

enum action { OPEN, LOCK, WAIT_FOR_LOCK, FIND_LOCK, DROP, RUN_SHELL, RUN_WINDOWS,
	      EXIT };

struct request
{
  enum action action;
  int fd, kind;
  int how;		/* for DROP, the way, otherwise the strength */
};

struct process
{
  pid_t pid;
  int requests, results;
};

/* A program that does two things, each when it gets a line: it closes the
   descriptor 9, then it ends.  An answer is an int, and thus 4 bytes. */
static const char shell_program[]
  = "echo abc; read line; exec 9<&-; echo abc; read line";

/* Return the strongest lock that others have.  For OFD and POSIX, this finds
   both kinds. */
static int
find_lock (int fd, int kind)
{
  int strength = lock (fd, kind, EXCLUSIVE) ? NONE
		 : lock (fd, kind, SHARED) ? SHARED : EXCLUSIVE;
  CHECK (lock (fd, kind, NONE));
  return strength;
}

static void __attribute__ ((noreturn))
serve (int requests, int results)
{
  struct request r;
  while (read (requests, &r, sizeof r) == sizeof r && r.action != EXIT)
    {
      if (r.action == RUN_SHELL || r.action == RUN_WINDOWS)
	{
	  CHECK (dup2 (requests, 0) == 0 && dup2 (results, 1) == 1);
#ifdef __CYGWIN__
	  /* This one ends when it gets a line. */
	  if (r.action == RUN_WINDOWS)
	    {
	      execl ("/cygdrive/c/windows/system32/cmd.exe", "cmd", "/c",
		     "echo abc& set /p x=", NULL);
	    }
#endif
	  execl ("/bin/sh", "sh", "-c", shell_program, NULL);
	  _exit (127);
	}
      int result = r.action == OPEN ? open_file ()
		   : r.action == LOCK ? lock (r.fd, r.kind, r.how)
		   : r.action == WAIT_FOR_LOCK
		   ? lock_range (r.fd, r.kind, r.how, true, 0, LOCKED)
		   : r.action == FIND_LOCK ? find_lock (r.fd, r.kind)
		   : (drop (r.fd, r.how), 0);
      CHECK (write (results, &result, sizeof result) == sizeof result);
    }
  _exit (0);
}

/* Start a process, which gets all descriptors of this one. */
static struct process
start_process (void)
{
  int requests[2], results[2];
  CHECK (pipe (requests) == 0 && pipe (results) == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (close (requests[1]) == 0 && close (results[0]) == 0);
      serve (requests[0], results[1]);
    }
  CHECK (close (requests[0]) == 0 && close (results[1]) == 0);
  return (struct process) { pid, requests[1], results[0] };
}

static void
ask (struct process p, enum action action, int fd, int kind, int how)
{
  struct request r = { action, fd, kind, how };
  CHECK (write (p.requests, &r, sizeof r) == sizeof r);
}

static int
get_answer (struct process p)
{
  int result;
  CHECK (read (p.results, &result, sizeof result) == sizeof result);
  return result;
}

static int
tell (struct process p, enum action action, int fd, int kind, int how)
{
  ask (p, action, fd, kind, how);
  return get_answer (p);
}

static void
end_process (struct process p)
{
  ask (p, EXIT, 0, 0, 0);
  CHECK (succeeds (p.pid));
}

static struct process observer;
static int observer_fd;

/* Call this before opening the file.  The observer keeps a lock behind what the
   tests lock, as otherwise Cygwin would forget everything about the file, also
   locks that were never released, when nobody else has or wants one. */
static void
start_observer (void)
{
  int fd = open_file ();
  CHECK (lock_range (fd, OFD, SHARED, false, LOCKED, 1));
  observer = start_process ();
  CHECK (close (fd) == 0);
  observer_fd = tell (observer, OPEN, 0, 0, 0);
}

/* Return the strongest lock that the observer sees. */
static int
held (int kind)
{
  return tell (observer, FIND_LOCK, observer_fd, kind, 0);
}

/* Return whether a lock ends soon.  Cygwin's exec() starts a new process, and
   the old one, which has the lock, too, can end a bit later. */
static bool
ends_soon (int kind)
{
  for (double end = now () + 10000; now () < end; sleep_ms (10))
    {
      if (held (kind) == NONE)
	{
	  return true;
	}
    }
  return false;
}

/*** Tests ***/

TEST (conflicts, 60, "flock() and fcntl() locks exclude only their own kind")
{
  start_observer ();
  int fd = open_file ();
  for (int i = 0; i < KINDS * KINDS * 4; i++)
    {
      int mine = i % KINDS, other = i / KINDS % KINDS;
      int strength = 1 + i / 9 % 2, wanted = 1 + i / 18;
      bool conflict = (mine == FLOCK) == (other == FLOCK)
		      && (strength == EXCLUSIVE || wanted == EXCLUSIVE);
      CHECK (lock (fd, mine, strength));
      CHECK (tell (observer, LOCK, observer_fd, other, wanted) == !conflict);
      CHECK (conflict || tell (observer, LOCK, observer_fd, other, NONE));
      CHECK (lock (fd, mine, NONE));
    }
}

/* The process has another kind of lock on the file, too, which ends with the
   first descriptor. */
FIX (kept_by_copies, 60, "a flock() lock lasts until all duplicates are closed")
{
  start_observer ();
  for (int i = 0; i < 4 * WAYS; i++)
    {
      int kind = i & 1 ? OFD : FLOCK, way = i / 4;
      int fd = open_file (), copy = dup (fd);
      if (i & 2)
	{
	  CHECK (lock (fd, kind, SHARED));
	}
      CHECK (lock (fd, POSIX, SHARED));
      if (!(i & 2))
	{
	  CHECK (lock (fd, kind, SHARED));
	}
      drop (copy, way);
      CHECK (held (kind) == SHARED);
      CHECK (held (POSIX) == (kind == OFD ? SHARED : NONE));
      drop (fd, way);
      CHECK (held (kind) == NONE);
    }
}

/* What random_closing() expects */
struct opened
{
  int users;		/* how many descriptors there are */
  int locks[2];		/* FLOCK and OFD */
};

enum { SLOTS = 5 };

static struct
{
  int fd;
  struct opened *file;	/* NULL if it's closed */
} slots[SLOTS];

static int posix_lock;

/* Return whether a slot should get a lock. */
static bool
is_available (int slot, int kind, int strength)
{
  int strongest = kind == OFD ? posix_lock : NONE;
  for (int i = 0; i < SLOTS; i++)
    {
      if (slots[i].file && (kind == POSIX || slots[i].file != slots[slot].file))
	{
	  int other = slots[i].file->locks[kind != FLOCK];
	  strongest = other > strongest ? other : strongest;
	}
    }
  return strength + strongest <= 2 * SHARED || strength == NONE
	 || strongest == NONE;
}

static int
expected_lock (int kind)
{
  int strongest = kind == POSIX ? posix_lock : NONE;
  for (int i = 0; i < SLOTS; i++)
    {
      if (slots[i].file && slots[i].file->locks[kind != FLOCK] > strongest)
	{
	  strongest = slots[i].file->locks[kind != FLOCK];
	}
    }
  return strongest;
}

static void
expect_closed (int slot)
{
  if (--slots[slot].file->users == 0)
    {
      free (slots[slot].file);
    }
  slots[slot].file = NULL;
  posix_lock = NONE;
}

FIX (random_closing, 60, "after random calls, all locks are as they should be")
{
  char history[100000] = "", *end = history;

  start_observer ();
  double timeout = now () + 1500;
  for (int i = 0; i < 100 || (i < 1000 && now () < timeout); i++)
    {
      int a = rand () / 16 % SLOTS, b = rand () / 16 % SLOTS;
      int choice = rand () / 16 % 4;
      if (!slots[a].file && !slots[b].file)
	{
	  end += sprintf (end, " open %d,", a);
	  slots[a].fd = open_file ();
	  slots[a].file = calloc (1, sizeof *slots[a].file);
	  slots[a].file->users = 1;
	}
      else if (!slots[a].file)
	{
	  end += sprintf (end, " dup %d to %d,", b, a);
	  slots[a].fd = dup (slots[b].fd);
	  slots[a].file = slots[b].file;
	  slots[a].file->users++;
	}
      else if (choice == 0)
	{
	  end += sprintf (end, " close %d,", a);
	  drop (slots[a].fd, i % 2 ? CLOSE : CLOSE_RANGE);
	  expect_closed (a);
	}
      else if (choice == 1 && slots[b].file && a != b)
	{
	  end += sprintf (end, " dup2 %d to %d,", b, a);
	  CHECK (dup2 (slots[b].fd, slots[a].fd) == slots[a].fd);
	  slots[b].file->users++;
	  expect_closed (a);
	  slots[a].file = slots[b].file;
	}
      else
	{
	  int kind = rand () / 16 % KINDS, strength = rand () / 16 % 3;
	  end += sprintf (end, " lock %d %s %d,", a, kinds[kind], strength);
	  bool available = is_available (a, kind, strength);
	  CHECK_CASE (history,
		      lock (slots[a].fd, kind, strength) == available);
	  if (!available)
	    {
	      /* If flock() can't change the strength, Linux has already dropped
		 the old lock, and Cygwin hasn't. */
	      CHECK (lock (slots[a].fd, kind, NONE));
	      strength = NONE;
	    }
	  *(kind == POSIX ? &posix_lock : &slots[a].file->locks[kind])
	    = strength;
	}
      CHECK_CASE (history, held (FLOCK) == expected_lock (FLOCK));
      CHECK_CASE (history, held (POSIX) == expected_lock (POSIX));
    }
}

TEST (shared_with_child, 60, "a flock() lock lasts until all processes close")
{
  start_observer ();
  for (int kind = FLOCK; kind <= OFD; kind++)
    {
      int fd = open_file ();
      CHECK (lock (fd, kind, EXCLUSIVE));
      struct process child = start_process ();
      CHECK (close (fd) == 0);
      CHECK (held (kind) == EXCLUSIVE);
      tell (child, DROP, fd, 0, CLOSE);
      CHECK (held (kind) == NONE);
      end_process (child);

      fd = open_file ();
      child = start_process ();
      /* The child locks, but the parent has the same descriptor. */
      CHECK (tell (child, LOCK, fd, kind, SHARED));
      CHECK (lock (fd, kind, EXCLUSIVE));
      end_process (child);
      CHECK (held (kind) == EXCLUSIVE);

      child = start_process ();
      CHECK (tell (child, LOCK, fd, kind, NONE));
      CHECK (held (kind) == NONE);
      CHECK (tell (child, LOCK, fd, kind, EXCLUSIVE));
      end_process (child);
      CHECK (held (kind) == EXCLUSIVE);
      CHECK (close (fd) == 0);
      CHECK (held (kind) == NONE);
    }
}

TEST (posix_and_child, 60, "a child doesn't share fcntl() locks")
{
  struct flock range = { .l_type = F_WRLCK, .l_len = LOCKED };
  start_observer ();
  int fd = open_file ();
  CHECK (lock (fd, FLOCK, EXCLUSIVE));
  CHECK (lock (fd, POSIX, EXCLUSIVE));
  struct process child = start_process ();
  CHECK (!tell (child, LOCK, fd, POSIX, SHARED));
  tell (child, DROP, fd, 0, CLOSE);
  CHECK (held (POSIX) == EXCLUSIVE);
  CHECK (held (FLOCK) == EXCLUSIVE);
  int child_fd = tell (child, OPEN, 0, 0, 0);
  CHECK (lock (fd, POSIX, NONE));
  CHECK (tell (child, LOCK, child_fd, POSIX, SHARED));
  CHECK (fcntl (fd, F_GETLK, &range) == 0);
  CHECK (range.l_type == F_RDLCK && range.l_pid == child.pid);
  end_process (child);
  CHECK (held (POSIX) == NONE);
}

/* Open the file as the descriptor 9, as a shell can only use small numbers. */
static void
open_as_9 (void)
{
  int fd = open_file ();
  CHECK (dup2 (fd, 9) == 9);
  CHECK (close (fd) == 0);
}

/* Let a process that runs the shell_program go on. */
static void
send_line (struct process shell)
{
  CHECK (write (shell.requests, "\n", 1) == 1);
}

TEST (kept_by_exec, 60, "exec() keeps locks, unless FD_CLOEXEC is set")
{
  start_observer ();
  for (int i = 0; i < 2 * KINDS; i++)
    {
      int kind = i / 2;
      bool close_on_exec = i % 2;
      open_as_9 ();
      CHECK (fcntl (9, F_SETFD, close_on_exec ? FD_CLOEXEC : 0) == 0);
      struct process p = start_process ();
      CHECK (close (9) == 0);
      CHECK (tell (p, LOCK, 9, kind, EXCLUSIVE));
      CHECK (tell (p, RUN_SHELL, 0, 0, 0));
      CHECK_CASE (kinds[kind], close_on_exec ? ends_soon (kind)
			       : held (kind) == EXCLUSIVE);
      send_line (p);
      CHECK (get_answer (p));
      CHECK_CASE (kinds[kind], ends_soon (kind));
      send_line (p);
      CHECK (succeeds (p.pid));
    }
}

#ifdef __CYGWIN__
FIX (kept_by_windows_program, 60, "exec() of a Windows program keeps locks")
{
  start_observer ();
  for (int i = 0; i < 2 * KINDS; i++)
    {
      int kind = i / 2;
      bool close_on_exec = i % 2;
      open_as_9 ();
      CHECK (fcntl (9, F_SETFD, close_on_exec ? FD_CLOEXEC : 0) == 0);
      struct process p = start_process ();
      CHECK (close (9) == 0);
      CHECK (tell (p, LOCK, 9, kind, EXCLUSIVE));
      CHECK (tell (p, RUN_WINDOWS, 0, 0, 0));
      if (close_on_exec)
	{
	  CHECK_CASE (kinds[kind], ends_soon (kind));
	}
      else
	{
	  sleep_ms (100);
	  CHECK_CASE (kinds[kind], held (kind) == EXCLUSIVE);
	}
      send_line (p);
      waitpid (p.pid, NULL, 0);
      CHECK_CASE (kinds[kind], ends_soon (kind));
    }
}
#endif

static void
wait_for_lock_and_tell (void *fd)
{
  CHECK (lock_range (open_file (), POSIX, EXCLUSIVE, true, 0, LOCKED));
  CHECK (write (*(int *) fd, "waiter\n", 7) == 7);
}

/* The new program makes its own lock while the old one still ends. */
RARE (exec_many_times, 60, "nobody gets an fcntl() lock during exec()")
{
  /* This is a program that starts itself $1 times, and then ends. */
  static const char script[] = "if [ $1 = 0 ]; then echo owner; "
			       "else exec sh -c \"$0\" \"$0\" $(($1 - 1)); fi";
  int fds[2];
  char first;
  CHECK (pipe (fds) == 0);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (lock (open_file (), POSIX, EXCLUSIVE));
      CHECK (write (fds[1], "l", 1) == 1);
      sleep_ms (100);
      CHECK (dup2 (fds[1], 1) == 1);
      execl ("/bin/sh", "sh", "-c", script, script, "100", NULL);
      _exit (127);
    }
  CHECK (read (fds[0], &first, 1) == 1);
  pid_t waiter = start_child (wait_for_lock_and_tell, &fds[1]);
  CHECK (read (fds[0], &first, 1) == 1);
  CHECK (first == 'o');
  CHECK (succeeds (pid) && succeeds (waiter));
}

FIX (kept_by_starting, 60, "starting programs keeps the lock of fcntl()")
{
  start_observer ();
  int fd = open_file ();
  CHECK (fcntl (fd, F_SETFD, FD_CLOEXEC) == 0);
  CHECK (lock (fd, POSIX, EXCLUSIVE));
  CHECK (system ("true") == 0);
  CHECK_CASE ("system()", held (POSIX) == EXCLUSIVE);
  CHECK (pclose (popen ("true", "r")) == 0);
  CHECK_CASE ("popen()", held (POSIX) == EXCLUSIVE);
#ifdef __CYGWIN__
  static const char *const argv[] = { "true", NULL };
  CHECK (spawnv (_P_WAIT, "/bin/true", argv) == 0);
  CHECK_CASE ("spawnv()", held (POSIX) == EXCLUSIVE);
#endif
  CHECK (close (fd) == 0);
  CHECK (held (POSIX) == NONE);
}

/* Start the shell_program without fork(). */
static struct process
spawn_shell (bool with_posix_spawn UNUSED)
{
  char *argv[] = { "sh", "-c", (char *) shell_program, NULL };
  int requests[2], results[2], copies[2] = { dup (0), dup (1) };
  pid_t pid = -1;

  CHECK (pipe (requests) == 0 && pipe (results) == 0);
  CHECK (dup2 (requests[0], 0) == 0 && dup2 (results[1], 1) == 1);
#ifdef __CYGWIN__
  if (!with_posix_spawn)
    {
      pid = spawnv (_P_NOWAIT, "/bin/sh", (const char *const *) argv);
    }
#endif
  if (pid < 0)
    {
      CHECK (posix_spawn (&pid, "/bin/sh", NULL, NULL, argv, environ) == 0);
    }
  for (int i = 0; i < 2; i++)
    {
      CHECK (dup2 (copies[i], i) == i && close (copies[i]) == 0);
    }
  CHECK (close (requests[0]) == 0 && close (results[1]) == 0);
  struct process p = { pid, requests[1], results[0] };
  CHECK (get_answer (p));
  return p;
}

/* The process has an fcntl() lock, too, which the program doesn't get. */
FIX (shared_with_spawned, 60, "spawned programs share the flock() locks")
{
  start_observer ();
  for (int i = 0; i < 8; i++)
    {
      int kind = i & 1 ? OFD : FLOCK, order = i & 2, program_first = i & 4;
      bool with_posix_spawn = __builtin_parity (i);
      open_as_9 ();
      CHECK (order || lock (9, POSIX, SHARED));
      CHECK (lock (9, kind, SHARED));
      CHECK (!order || lock (9, POSIX, SHARED));
      struct process p = spawn_shell (with_posix_spawn);
      CHECK (held (kind) == SHARED);
      if (!program_first)
	{
	  CHECK (close (9) == 0);
	  CHECK (held (kind) == SHARED);
	  CHECK (held (POSIX) == (kind == OFD ? SHARED : NONE));
	}
      send_line (p);
      CHECK (get_answer (p));
      CHECK (held (kind) == (program_first ? SHARED : NONE));
      CHECK (held (POSIX) == (program_first ? SHARED : NONE));
      send_line (p);
      CHECK (succeeds (p.pid));
      if (program_first)
	{
	  CHECK (held (kind) == SHARED && held (POSIX) == SHARED);
	  CHECK (close (9) == 0);
	  CHECK (held (kind) == NONE && held (POSIX) == NONE);
	}
    }
}

TEST (wakes_up, 60, "who waits for a lock gets it however it ends")
{
  enum { UNLOCK = WAYS, END, KILL, ALL_WAYS };

  start_observer ();
  for (int i = 0; i < KINDS * ALL_WAYS; i++)
    {
      int kind = i % KINDS, way = i / KINDS;
      struct process owner = start_process ();
      int fd = tell (owner, OPEN, 0, 0, 0);
      CHECK (tell (owner, LOCK, fd, kind, EXCLUSIVE));
      ask (observer, WAIT_FOR_LOCK, observer_fd, kind, SHARED);
      CHECK (!readable (observer.results, 50));
      if (way == END)
	{
	  end_process (owner);
	}
      else if (way == KILL)
	{
	  CHECK (kill (owner.pid, SIGKILL) == 0);
	  CHECK (!succeeds (owner.pid));
	}
      else if (way == UNLOCK)
	{
	  CHECK (tell (owner, LOCK, fd, kind, NONE));
	}
      else
	{
	  tell (owner, DROP, fd, 0, way);
	}
      CHECK_CASE (kinds[kind], readable (observer.results, 10000));
      CHECK (get_answer (observer));
      CHECK (tell (observer, LOCK, observer_fd, kind, NONE));
      if (way < END)
	{
	  end_process (owner);
	}
    }
}

/* End a process so that it can't do anything about its locks. */
static void
terminate (pid_t pid)
{
#ifdef __CYGWIN__
  HANDLE h = OpenProcess (PROCESS_TERMINATE, FALSE,
			  cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid));
  CHECK (TerminateProcess (h, 1) && CloseHandle (h));
#else
  CHECK (kill (pid, SIGKILL) == 0);
#endif
  CHECK (!succeeds (pid));
}

/* This also happens to the locks of Windows programs, for example. */
FIX (abandoned, 60, "two processes that wait get an abandoned lock")
{
  for (int kind = 0; kind < KINDS; kind++)
    {
      struct process owner = start_process (), waiting[2];
      int fd[2];
      CHECK (tell (owner, LOCK, tell (owner, OPEN, 0, 0, 0), kind, EXCLUSIVE));
      for (int i = 0; i < 2; i++)
	{
	  waiting[i] = start_process ();
	  fd[i] = tell (waiting[i], OPEN, 0, 0, 0);
	  ask (waiting[i], WAIT_FOR_LOCK, fd[i], kind, EXCLUSIVE);
	}
      CHECK (!readable (waiting[0].results, 200));
      CHECK (!readable (waiting[1].results, 0));
      terminate (owner.pid);
      struct pollfd both[] = { { waiting[0].results, POLLIN, 0 },
			       { waiting[1].results, POLLIN, 0 } };
      CHECK_CASE (kinds[kind], poll (both, 2, 5000) == 1);
      int first = both[0].revents == 0;
      CHECK (get_answer (waiting[first]));
      CHECK (tell (waiting[first], LOCK, fd[first], kind, NONE));
      CHECK (get_answer (waiting[!first]));
      end_process (waiting[0]);
      end_process (waiting[1]);
    }
}

static void
wait_for_byte (void *start)
{
  CHECK (lock_range (open_file (), POSIX, SHARED, true, *(int *) start, 1));
}

/* The process changes a part of its lock in all ways that it can overlap. */
TEST (part_is_free, 60, "who waits for a part of a lock gets it, too")
{
  static const int cases[][5] = {
    /* start and size of the lock, and of the change, and the wanted byte */
    { 0, 100, 0, 100, 60 }, { 0, 100, 0, 50, 10 }, { 0, 100, 50, 50, 60 },
    { 0, 100, 25, 50, 60 }, { 0, 100, 50, 100, 60 }, { 50, 100, 0, 100, 60 },
    { 25, 50, 0, 100, 60 } };
  for (size_t i = 0; i < 2 * COUNT_OF (cases); i++)
    {
      const int *c = cases[i / 2];
      int fd = open_file (), byte = c[4];
      CHECK (lock_range (fd, POSIX, EXCLUSIVE, false, c[0], c[1]));
      pid_t pid = start_child (wait_for_byte, &byte);
      sleep_ms (50);
      CHECK (waitpid (pid, NULL, WNOHANG) == 0);
      CHECK (lock_range (fd, POSIX, i % 2 ? SHARED : NONE, false, c[2], c[3]));
      CHECK (succeeds (pid));
      CHECK (close (fd) == 0);
    }
}

static void *
lock_and_close (void *kind)
{
  int fd = open_file ();
  CHECK (lock_range (fd, *(int *) kind, EXCLUSIVE, true, 0, LOCKED));
  CHECK (close (fd) == 0);
  return NULL;
}

TEST (open_while_waiting, 60, "threads can open files while one waits")
{
  for (int kind = 0; kind < KINDS; kind++)
    {
      struct process owner = start_process ();
      int fd = tell (owner, OPEN, 0, 0, 0);
      CHECK (tell (owner, LOCK, fd, kind, EXCLUSIVE));
      pthread_t waiting = start_thread (lock_and_close, &kind);
      sleep_ms (200);
      check_unlocked ();
      CHECK (tell (owner, LOCK, fd, kind, NONE));
      CHECK (ends (waiting, 10000));
      end_process (owner);
    }
}

FIX (invalid_arguments, 60, "fcntl() checks its arguments")
{
  static const int commands[] = { F_GETLK, F_SETLK, F_SETLKW,
				  F_OFD_GETLK, F_OFD_SETLK, F_OFD_SETLKW };
  int fd = open_file ();
  for (size_t i = 0; i < COUNT_OF (commands); i++)
    {
      struct flock range = { .l_type = F_WRLCK, .l_whence = 77 };
      CHECK (fails (fcntl (fd, commands[i], &range), EINVAL));
      CHECK (fails (fcntl (fd, commands[i], invalid), EFAULT));
      check_unlocked ();
    }
}

/* Check that this process can't lock 1 byte at 100 + *offset, but others. */
static void
check_locked_byte (void *offset)
{
  int fd = open_file ();
  struct flock range = { .l_type = F_WRLCK, .l_whence = SEEK_SET };
  CHECK (fcntl (fd, F_GETLK, &range) == 0);
  CHECK (range.l_type == F_WRLCK && range.l_pid == getppid ());
  CHECK (range.l_start == 100 + *(int *) offset && range.l_len == 1);
}

FIX (relative, 60, "fcntl() locks can start before or after the position")
{
  int fd = open_file ();
  CHECK (lseek (fd, 100, SEEK_SET) == 100);
  for (int offset = -100; offset <= 100; offset += 50)
    {
      struct flock range = { .l_type = F_WRLCK, .l_whence = SEEK_CUR,
			     .l_start = offset, .l_len = 1 };
      CHECK (fcntl (fd, F_SETLK, &range) == 0);
      CHECK (succeeds (start_child (check_locked_byte, &offset)));
      range.l_type = F_UNLCK;
      CHECK (fcntl (fd, F_SETLK, &range) == 0);
      check_unlocked ();
    }
}

TEST (weaker_and_stronger, 60, "a lock can become shared, and exclusive again")
{
  start_observer ();
  for (int kind = 0; kind < KINDS; kind++)
    {
      struct process a = start_process (), b = start_process ();
      int a_fd = tell (a, OPEN, 0, 0, 0), b_fd = tell (b, OPEN, 0, 0, 0);

      CHECK (tell (a, LOCK, a_fd, kind, EXCLUSIVE));
      ask (b, WAIT_FOR_LOCK, b_fd, kind, SHARED);
      ask (observer, WAIT_FOR_LOCK, observer_fd, kind, SHARED);
      CHECK (!readable (b.results, 50) && !readable (observer.results, 0));
      CHECK (tell (a, LOCK, a_fd, kind, SHARED));
      CHECK (get_answer (b) && get_answer (observer));

      CHECK (!tell (b, LOCK, b_fd, kind, EXCLUSIVE));
      CHECK (tell (b, LOCK, b_fd, kind, SHARED));
      ask (a, WAIT_FOR_LOCK, a_fd, kind, EXCLUSIVE);
      CHECK (!readable (a.results, 50));
      CHECK (tell (b, LOCK, b_fd, kind, NONE));
      CHECK (!readable (a.results, 50));
      CHECK (tell (observer, LOCK, observer_fd, kind, NONE));
      CHECK (get_answer (a));
      CHECK (held (kind) == EXCLUSIVE);
      end_process (a);
      end_process (b);
    }
}

static void
unlock_later (void *kind)
{
  sleep_ms (250);
  ask (observer, LOCK, observer_fd, *(int *) kind, NONE);
}

TEST (signals_while_waiting, 60, "signals interrupt the wait, or it goes on")
{
  start_observer ();
  int fd = open_file ();
  for (int kind = 0; kind < KINDS; kind++)
    {
      CHECK (tell (observer, LOCK, observer_fd, kind, EXCLUSIVE));
      set_alarm (count_signal, 0, 100, 0);
      CHECK (!lock_range (fd, kind, SHARED, true, 0, LOCKED));	/* EINTR */

      pid_t pid = start_child (unlock_later, &kind);
      signals = 0;
      set_alarm (count_signal, SA_RESTART, 50, 50);
      CHECK (lock_range (fd, kind, EXCLUSIVE, true, 0, LOCKED));
      stop_alarm ();
      CHECK (signals > 0);
      CHECK (get_answer (observer) && succeeds (pid));
      CHECK (held (kind) == EXCLUSIVE);
      CHECK (lock (fd, kind, NONE));
    }
}

/* Cygwin thought that the child waits for the lock that both have. */
FIX (wait_with_child, 60, "F_OFD_SETLKW can wait if the process has a child")
{
  int kind = OFD, fd = open_file ();
  CHECK (lock_range (fd, OFD, EXCLUSIVE, false, LOCKED + 1, 1));
  struct process child = start_process ();
  start_observer ();
  CHECK (tell (observer, LOCK, observer_fd, OFD, EXCLUSIVE));
  pid_t pid = start_child (unlock_later, &kind);
  CHECK (lock_range (fd, OFD, EXCLUSIVE, true, 0, LOCKED));
  CHECK (get_answer (observer) && succeeds (pid));
  end_process (child);
}

static void
leave_lock_to_child (void *arg UNUSED)
{
  CHECK (lock (open_file (), OFD, EXCLUSIVE));
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      sleep_ms (800);
    }
}

FIX (idle_wait, 60, "waiting for the lock of an ended process needs no CPU")
{
  CHECK (succeeds (start_child (leave_lock_to_child, NULL)));
  int fd = open_file ();
  double begin = cpu_ms ();
  CHECK (!lock (fd, POSIX, EXCLUSIVE));
  CHECK (lock_range (fd, POSIX, EXCLUSIVE, true, 0, LOCKED));
  CHECK (cpu_ms () - begin < 200);
}

static void *
wait_for_lock (void *fd)
{
  lock_range (*(int *) fd, POSIX, EXCLUSIVE, true, 0, LOCKED);
  CHECK (!"it waits");
  return NULL;
}

TEST (cancel_while_waiting, 60, "a thread can be cancelled while it waits")
{
  start_observer ();
  int fd = open_file ();
  CHECK (tell (observer, LOCK, observer_fd, POSIX, EXCLUSIVE));
  pthread_t thread = start_thread (wait_for_lock, &fd);
  sleep_ms (200);
  CHECK (pthread_cancel (thread) == 0);
  CHECK (ends (thread, 10000));
  check_unlocked ();
  CHECK (tell (observer, LOCK, observer_fd, POSIX, NONE));
  CHECK (held (POSIX) == NONE);
  CHECK (lock (fd, POSIX, EXCLUSIVE));
}

/* Two descriptors with OFD locks, and the process with its POSIX locks, are
   three owners, which exclude each other. */
TEST (random_ranges, 60, "random locks of parts of a file are independent")
{
  enum { OWNERS = 3, BYTES = 12 };
  int fds[OWNERS], locks[OWNERS][BYTES] = { };

  for (int i = 0; i < OWNERS; i++)
    {
      fds[i] = open_file ();
    }
  double timeout = now () + 500;
  for (int i = 0; now () < timeout; i++)
    {
      int owner = rand () / 16 % OWNERS, strength = rand () / 16 % 3;
      int start = rand () / 16 % BYTES, size = rand () / 16 % (BYTES - start);
      int end = size ? start + size : BYTES;	/* 0 means all up to the end */
      bool available = true;
      for (int j = start; j < end; j++)
	{
	  for (int other = 0; other < OWNERS; other++)
	    {
	      int both = strength + locks[other][j];
	      available = available && (other == owner || !strength
					|| both == strength || both <= 2);
	    }
	}
      CHECK (lock_range (fds[owner], owner ? OFD : POSIX, strength, false,
			 start, size) == available);
      for (int j = start; available && j < end; j++)
	{
	  locks[owner][j] = strength;
	}
      if (i % 50 == 0)
	{
	  drop (fds[owner], i / 50 % WAYS);
	  fds[owner] = open_file ();
	  memset (locks[owner], 0, sizeof locks[owner]);
	  memset (locks[0], 0, sizeof locks[0]);
	}
    }
}

enum { ROUNDS = 12 };

/* Count up in the file, each time with a lock. */
static void
count_up (void *kind)
{
  int fd = open_file (), count;
  for (int i = 0; i < ROUNDS; i++)
    {
      CHECK (lock_range (fd, *(int *) kind, EXCLUSIVE, true, 0, LOCKED));
      CHECK (pread (fd, &count, sizeof count, 0) == sizeof count);
      count++;
      CHECK (pwrite (fd, &count, sizeof count, 0) == sizeof count);
      if (i % 3)
	{
	  CHECK (lock (fd, *(int *) kind, NONE));
	}
      else
	{
	  drop (fd, i % WAYS);
	  fd = open_file ();
	}
    }
  CHECK (close (fd) == 0);
}

static void *
count_up_in_thread (void *kind)
{
  count_up (kind);
  return NULL;
}

/* Let several processes or threads count up. */
static void
check_counting (int kind, bool with_threads)
{
  enum { COUNT = 4 };
  pthread_t threads[COUNT];
  pid_t pids[COUNT];
  int fd = open_file (), count = 0;

  CHECK (pwrite (fd, &count, sizeof count, 0) == sizeof count);
  for (int i = 0; i < COUNT; i++)
    {
      if (with_threads)
	{
	  threads[i] = start_thread (count_up_in_thread, &kind);
	}
      else
	{
	  pids[i] = start_child (count_up, &kind);
	}
    }
  for (int i = 0; i < COUNT; i++)
    {
      CHECK (with_threads ? pthread_join (threads[i], NULL) == 0
	     : succeeds (pids[i]));
    }
  CHECK (pread (fd, &count, sizeof count, 0) == sizeof count);
  CHECK_CASE (kinds[kind], count == COUNT * ROUNDS);
  CHECK (close (fd) == 0);
}

TEST (processes_count, 60, "only one process at a time has an exclusive lock")
{
  for (int kind = 0; kind < KINDS; kind++)
    {
      check_counting (kind, false);
    }
}

TEST (threads_count, 60, "only one thread at a time has an exclusive lock")
{
  /* If several threads of a process wait for OFD locks, Cygwin wrongly thinks
     that this is a deadlock. */
  check_counting (FLOCK, true);
}
