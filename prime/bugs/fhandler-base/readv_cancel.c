/* readv() leaks its buffer if the thread is cancelled while it waits, or if a
   signal handler leaves it with siglongjmp() */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <sys/uio.h>
#ifdef __CYGWIN__
#include <windows.h>
#include <psapi.h>
#endif

#define HALF (4 << 20)
static int p[2];
static char a[HALF], b[HALF];
static sigjmp_buf env;

static void on_alarm (int sig) { siglongjmp (env, 1); }

static long
memory (void)
{
#ifdef __CYGWIN__
  PROCESS_MEMORY_COUNTERS_EX c = { sizeof c };
  GetProcessMemoryInfo (GetCurrentProcess (), (PROCESS_MEMORY_COUNTERS *) &c, sizeof c);
  return c.PrivateUsage;
#else
  long size = 0, n;
  FILE *f = fopen ("/proc/self/statm", "r");
  fscanf (f, "%ld %ld %ld %ld %ld %ld", &n, &n, &n, &n, &n, &size);
  fclose (f);
  return size * 4096;
#endif
}

static void *
reader (void *arg)
{
  struct iovec iov[2] = { { a, HALF }, { b, HALF } };
  readv (p[0], iov, 2);
  return NULL;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  long before = 0;
  for (int i = 0; i < 22; i++)
    {
      pthread_t t;
      pipe (p);
      if (i == 2)
	before = memory ();
      pthread_create (&t, NULL, reader, NULL);
      usleep (50000);
      pthread_cancel (t);
      pthread_join (t, NULL);
      close (p[0]);
      close (p[1]);
    }
  pipe (p);
  long leak = (memory () - before) / 20;
  printf ("%s %ld bytes lost for each cancelled readv () of %d bytes; "
	  "expected about 0\n", leak > HALF ? "BUG" : "ok", leak, 2 * HALF);
  signal (SIGALRM, on_alarm);
  before = memory ();
  volatile int i;
  for (i = 0; i < 20; i++)
    if (!sigsetjmp (env, 1))
      {
	ualarm (50000, 0);
	reader (NULL);
      }
  leak = (memory () - before) / 20;
  printf ("%s %ld bytes lost for each readv () that a handler left with "
	  "siglongjmp (); expected about 0\n", leak > HALF ? "BUG" : "ok", leak);
  return 0;
}
