/* test.h: what the test programs in this directory share

   A program consists of tests, e.g.:

	TEST (empty_pipe, 5, "poll() doesn't call an empty pipe readable")
	{
	  int fds[2];
	  CHECK (pipe (fds) == 0);
	  CHECK (!readable (fds[0], 0));
	}

   Each test runs in a process of its own, for up to that many seconds, in a
   new directory, which is deleted afterwards, together with all processes that
   the test has left behind.  It passes if it returns.  A failed CHECK ends it.

   There are three kinds of them:

	TEST	Works with an official DLL, too, and has to go on working.
	FIX	Something that this fork fixes.  Fails with an official DLL.
	RARE	The same, but it doesn't fail each time, e.g. a race.

   Most tests also compile on Linux, and pass there.  That shows that they
   expect the right thing.  What only makes sense on Cygwin, or is different
   there on purpose, is in #ifdef __CYGWIN__.

   Usage: PROGRAM [-l] [-o] [-n COUNT] [TEST]...
	-l	list the tests
	-o	this is an official DLL: a FIX has to fail
	-n	run each test COUNT times
	TEST	only run these tests */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef __CYGWIN__
#include <sys/cygwin.h>
#include <windows.h>
#endif

#define UNUSED __attribute__ ((unused))

enum kind { KIND_TEST, KIND_FIX, KIND_RARE };

static struct test
{
  const char *name, *what;
  void (*run) (void);
  int seconds, line;
  enum kind kind;
} tests[200];

static int test_count;

#define DEFINE_TEST(kind_, name_, seconds_, what_) \
  static void test_##name_ (void); \
  static void __attribute__ ((constructor)) add_##name_ (void) \
  { \
    tests[test_count++] = (struct test) { #name_, what_, test_##name_, \
					  seconds_, __LINE__, kind_ }; \
  } \
  static void test_##name_ (void)

#define TEST(name, seconds, what) DEFINE_TEST (KIND_TEST, name, seconds, what)
#define FIX(name, seconds, what) DEFINE_TEST (KIND_FIX, name, seconds, what)
#define RARE(name, seconds, what) DEFINE_TEST (KIND_RARE, name, seconds, what)

/* What a process returns if a CHECK fails, or for SKIP */
enum { FAILED = 1, SKIPPED = 77 };

/* End this process unless the condition is true.  Threads and child processes
   can use it, too, but whoever starts a child has to look at its status, e.g.
   with CHECK (succeeds (pid)). */
#define CHECK(condition) \
  ((condition) ? (void) 0 : check_failed (__FILE__, __LINE__, #condition))

static void __attribute__ ((noreturn))
check_failed (const char *file, int line, const char *condition)
{
  int error = errno;
  fprintf (stderr, "        %s:%d: not true: %s (errno: %s)\n", file, line,
	   condition, strerror (error));
  _exit (FAILED);
}

/* End this test, because this system can't run it. */
#define SKIP(why) \
  (fprintf (stderr, "        %s\n", why), _exit (SKIPPED))

/* A pointer that no program may use.  It's volatile, so that the compiler can't
   warn about it. */
static void *const volatile invalid UNUSED = (void *) 8;

/* Return the time in milliseconds.  All processes have the same clock. */
static inline double
now (void)
{
  struct timespec t;
  clock_gettime (CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static inline void
sleep_ms (double ms)
{
  usleep (ms * 1000);
}

/* Use the CPU for that long, because sleep_ms() ends at a tick of the system
   timer on Cygwin, and these are up to 15.6 ms apart. */
static inline void
spin_ms (double ms)
{
  double end = now () + ms;
  while (now () < end)
    {
    }
}

static inline struct timespec
milliseconds (double ms)
{
  time_t s = ms / 1000;
  return (struct timespec) { s, (ms - s * 1e3) * 1e6 };
}

/* Return how much CPU time this process has used, in milliseconds. */
static inline double
cpu_ms (void)
{
#ifdef __CYGWIN__
  /* For clock(), Windows only looks who is running at each tick of the system
     timer, and at these, threads wake up.  So count the cycles instead. */
  static double cycles_per_ms;
  ULONG64 cycles;
  if (cycles_per_ms == 0)
    {
      double begin = now ();
      cycles = __builtin_ia32_rdtsc ();
      sleep_ms (50);
      cycles_per_ms = (__builtin_ia32_rdtsc () - cycles) / (now () - begin);
    }
  CHECK (QueryProcessCycleTime (GetCurrentProcess (), &cycles));
  return cycles / cycles_per_ms;
#else
  return clock () * 1e3 / CLOCKS_PER_SEC;
#endif
}

/* Call poll() for one descriptor, and return what is ready, or 0. */
static inline int
poll_one (int fd, int events, int ms)
{
  struct pollfd p = { fd, events, 0 };
  int res = poll (&p, 1, ms);
  CHECK (res >= 0);
  CHECK ((res == 1) == (p.revents != 0));
  return p.revents;
}

/* Wait until there is something to read, for up to ms milliseconds.  Return
   whether there is. */
static inline bool
readable (int fd, int ms)
{
  return poll_one (fd, POLLIN, ms) & POLLIN;
}

static inline bool
writable (int fd, int ms)
{
  return poll_one (fd, POLLOUT, ms) & POLLOUT;
}

static inline void
set_nonblocking (int fd, bool on)
{
  int flags = fcntl (fd, F_GETFL);
  CHECK (flags >= 0);
  CHECK (fcntl (fd, F_SETFL,
		on ? flags | O_NONBLOCK : flags & ~O_NONBLOCK) == 0);
}

static inline void
handle_signal (int signal, void (*handler) (int), int flags)
{
  struct sigaction action = { .sa_handler = handler, .sa_flags = flags };
  CHECK (sigaction (signal, &action, NULL) == 0);
}

/* Send SIGALRM to this process after ms milliseconds, and then every repeat
   milliseconds, unless that is 0.  A test that needs a signal while it waits
   should repeat it, because a busy machine might not wait yet at the first. */
static inline void
set_alarm (void (*handler) (int), int flags, int ms, int repeat)
{
  struct itimerval timer = { { repeat / 1000, repeat % 1000 * 1000 },
			     { ms / 1000, ms % 1000 * 1000 } };
  handle_signal (SIGALRM, handler, flags);
  CHECK (setitimer (ITIMER_REAL, &timer, NULL) == 0);
}

/* If a last signal comes late, it does nothing. */
static inline void
stop_alarm (void)
{
  set_alarm (SIG_IGN, 0, 0, 0);
}

/* A handler that counts how often it was called */
static volatile int signals UNUSED;

static inline void
count_signal (int signal UNUSED)
{
  signals++;
}

/* A handler that leaves whatever it has interrupted */
static sigjmp_buf jump_target UNUSED;

static inline void
jump (int signal UNUSED)
{
  siglongjmp (jump_target, 1);
}

/* Start a child process, which calls run (arg), then exits with status 0. */
static inline pid_t
start_child (void (*run) (void *), void *arg)
{
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      run (arg);
      _exit (0);
    }
  return pid;
}

/* Wait until a child has ended, and return whether its exit status is 0. */
static inline bool
succeeds (pid_t pid)
{
  int status;
  CHECK (waitpid (pid, &status, 0) == pid);
  return WIFEXITED (status) && WEXITSTATUS (status) == 0;
}

/* Return whether SIGKILL ends a child within 3 s. */
static inline bool
can_be_killed (pid_t child)
{
  int status;
  pid_t ended = 0;
  CHECK (kill (child, SIGKILL) == 0);
  for (int i = 0; i < 300 && ended == 0; i++)
    {
      sleep_ms (10);
      ended = waitpid (child, &status, WNOHANG);
    }
  return ended == child && WIFSIGNALED (status) && WTERMSIG (status) == SIGKILL;
}

static inline pthread_t
start_thread (void *(*run) (void *), void *arg)
{
  pthread_t thread;
  CHECK ((errno = pthread_create (&thread, NULL, run, arg)) == 0);
  return thread;
}

/* Wait until a thread has ended, for up to ms milliseconds.  Return whether it
   has. */
static inline bool
ends (pthread_t thread, int ms)
{
  struct timespec end;
  clock_gettime (CLOCK_REALTIME, &end);
  end.tv_sec += ms / 1000;
  end.tv_nsec += ms % 1000 * 1000000;
  if (end.tv_nsec >= 1000000000)
    {
      end.tv_nsec -= 1000000000;
      end.tv_sec++;
    }
  return pthread_timedjoin_np (thread, NULL, &end) == 0;
}

#ifdef __CYGWIN__
/* Return how many handles this process has open. */
static inline int
count_handles (void)
{
  DWORD count;
  CHECK (GetProcessHandleCount (GetCurrentProcess (), &count));
  return count;
}
#endif

#ifdef __CYGWIN__
/* All processes of the current test.  A process that hangs in close() ignores
   SIGKILL, and Windows programs don't have a process group, but Windows can end
   the whole job. */
static HANDLE job;
#endif

/* Run a test in this new process. */
static void __attribute__ ((noreturn))
run_test (const struct test *test)
{
#ifdef __CYGWIN__
  CHECK (AssignProcessToJobObject (job, GetCurrentProcess ()));
  CloseHandle (job);
#endif
  setsid ();
  test->run ();
  _exit (0);
}

/* End the process pid of a test, and all that it has started. */
static void
end_test (pid_t pid)
{
  kill (-pid, SIGKILL);
#ifdef __CYGWIN__
  TerminateJobObject (job, 1);
  /* Until they have ended, a new pty can't have the number of one of theirs,
     and then posix_openpt() sometimes fails. */
  JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info;
  double end = now () + 10000;
  while (QueryInformationJobObject (job, JobObjectBasicAccountingInformation,
				    &info, sizeof info, NULL)
	 && info.ActiveProcesses > 0 && now () < end)
    {
      sleep_ms (1);
    }
  CloseHandle (job);
#endif
}

/* Run a test, and print the result.  Return false if it isn't what it should
   be.
   official: whether a FIX should fail */
static bool
report_test (const struct test *test, bool official)
{
  char directory[] = "/tmp/test-XXXXXX", command[40];
  int status = 0;
  bool ended = false, passed, skipped;
  CHECK (mkdtemp (directory));
  double begin = now (), end = begin + test->seconds * 1e3;

#ifdef __CYGWIN__
  SECURITY_ATTRIBUTES inherit = { sizeof inherit, NULL, TRUE };
  CHECK ((job = CreateJobObjectA (&inherit, NULL)));
#endif
  fflush (stdout);
  pid_t pid = fork ();
  CHECK (pid >= 0);
  if (pid == 0)
    {
      CHECK (chdir (directory) == 0);
      run_test (test);
    }
  while (!(ended = waitpid (pid, &status, WNOHANG) == pid) && now () < end)
    {
      sleep_ms (2);
    }
  double took = now () - begin;
  end_test (pid);
  if (!ended)
    {
      waitpid (pid, NULL, 0);
    }
  snprintf (command, sizeof command, "rm -rf %s", directory);
  if (system (command) != 0)
    {
      fprintf (stderr, "        can't delete %s\n", directory);
    }

  passed = ended && WIFEXITED (status) && WEXITSTATUS (status) == 0;
  skipped = ended && WIFEXITED (status) && WEXITSTATUS (status) == SKIPPED;
  if (ended && WIFSIGNALED (status))
    {
      fprintf (stderr, "        ended by signal %d\n", WTERMSIG (status));
    }
  bool as_expected = skipped
		     || (official && test->kind == KIND_RARE)
		     || passed == !(official && test->kind == KIND_FIX);
  printf ("%s  %-28s %6.0f ms  %s%s\n",
	  skipped ? "skipped" : passed ? "ok     " : ended ? "FAILED " : "HUNG   ",
	  test->name, took, test->what,
	  as_expected ? official && !passed ? " (as expected)" : ""
	  : passed ? " (unexpected)" : "");
  fflush (stdout);
  return as_expected;
}

static int
compare_tests (const void *a, const void *b)
{
  return ((const struct test *) a)->line - ((const struct test *) b)->line;
}

int
main (int argc, char **argv)
{
  struct utsname u;
  int option, count = 1, bad = 0, run = 0;
  bool list = false, official = false;

#ifdef __CYGWIN__
  /* In a private Cygwin, PATH can contain the programs of the installed one,
     which don't get any arguments from programs with another DLL. */
  setenv ("PATH", "/usr/bin:/bin", 1);
#endif
  qsort (tests, test_count, sizeof *tests, compare_tests);
  while ((option = getopt (argc, argv, "lon:")) != -1)
    {
      switch (option)
	{
	case 'l':
	  list = true;
	  break;
	case 'o':
	  official = true;
	  break;
	case 'n':
	  if ((count = atoi (optarg)) > 0)
	    break;
	  fprintf (stderr, "-n needs a positive number\n");
	  return 2;
	default:
	  return 2;
	}
    }
  for (int i = optind; i < argc; i++)
    {
      bool found = false;
      for (int j = 0; j < test_count; j++)
	{
	  found = found || strcmp (argv[i], tests[j].name) == 0;
	}
      if (!found)
	{
	  fprintf (stderr, "There is no test %s\n", argv[i]);
	  return 2;
	}
    }
  uname (&u);
  if (!list)
    {
      printf ("%s, %s %s\n", argv[0], u.sysname, u.release);
    }
  for (int i = 0; i < test_count; i++)
    {
      bool wanted = optind == argc;
      for (int j = optind; j < argc; j++)
	{
	  wanted = wanted || strcmp (argv[j], tests[i].name) == 0;
	}
      if (list && wanted)
	{
	  static const char *const kinds[] = { "TEST", "FIX ", "RARE" };
	  printf ("%s  %-28s %s\n", kinds[tests[i].kind], tests[i].name,
		  tests[i].what);
	}
      for (int j = 0; wanted && !list && j < count; j++)
	{
	  run++;
	  bad += !report_test (&tests[i], official);
	}
    }
  if (!list)
    {
      printf ("%d of %d as expected\n", run - bad, run);
    }
  return bad > 0;
}
