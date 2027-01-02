/* A process writes to a pipe, and signals without SA_RESTART interrupt it.  It
   goes on after the bytes which write() says it has written.  The reader checks
   that all bytes arrive once and in the right order.  Needs luck, so do this
   with 6 pipes at once, for 25 s. */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static unsigned char b[100000];
static void handler (int s) { }
static unsigned char byte (uint64_t pos) { return (pos * 2654435761u) >> 23; }

static void writer (int fd)
{
  struct sigaction sa = { .sa_handler = handler };
  sigaction (SIGALRM, &sa, NULL);
  struct itimerval it = { { 0, 30000 }, { 0, 30000 } };
  setitimer (ITIMER_REAL, &it, NULL);
  time_t end = time (NULL) + 25;
  for (uint64_t pos = 0; time (NULL) < end; )
    {
      for (size_t i = 0; i < sizeof b; i++)
	b[i] = byte (pos + i);
      ssize_t n = write (fd, b, sizeof b);
      if (n > 0)
	pos += n;
      else if (errno != EINTR)
	break;
    }
  _exit (0);
}

static void reader (int fd)
{
  uint64_t pos = 0;
  ssize_t n;
  while ((n = read (fd, b, 1 + rand () % 30000)) > 0)
    {
      for (ssize_t i = 0; i < n; i++)
	if (b[i] != byte (pos + i))
	  {
	    printf ("BUG byte %llu of a pipe is wrong, because write() sent more than it said; expected: all in order\n", (unsigned long long) pos + i);
	    _exit (1);
	  }
      pos += n;
      usleep (1000);
    }
  _exit (0);
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2], st, left = 6, bad = 0;
  setpgid (0, 0);
  for (int i = 0; i < left; i++)
    {
      srand (i);
      pipe (p);
      if (fork () == 0) { close (p[0]); writer (p[1]); }
      if (fork () == 0) { close (p[1]); reader (p[0]); }
      close (p[0]); close (p[1]);
    }
  while (!bad && wait (&st) > 0)
    bad = WIFEXITED (st) && WEXITSTATUS (st) == 1;
  if (!bad)
    printf ("ok all bytes arrived in order\n");
  signal (SIGTERM, SIG_IGN);
  kill (0, SIGTERM);
}
