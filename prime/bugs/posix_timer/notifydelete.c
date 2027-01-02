/* timer_delete() just when the thread of SIGEV_THREAD starts.  */
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef __CYGWIN__
#include <windows.h>
#endif

static volatile int hits, wrong;
static int value;

static void
notify (union sigval v)
{
  __sync_fetch_and_add (&hits, 1);
  if (v.sival_ptr != &value)
    wrong++;
}

static void
child ()
{
  for (int i = 0; i < 1000; i++)
    {
      timer_t t;
      struct sigevent ev = {.sigev_notify = SIGEV_THREAD};
      ev.sigev_notify_function = notify;
      ev.sigev_value.sival_ptr = &value;
      struct itimerspec it = {{0, 0}, {1, 0}};
      timer_create (CLOCK_REALTIME, &ev, &t);
      timer_settime (t, TIMER_ABSTIME, &it, NULL);	/* expires at once */
      for (volatile int n = rand () % 100000; n > 0; n--)
	;
      timer_delete (t);
#ifdef __CYGWIN__
      /* anything else in the process may get the memory now */
      void *p[4];
      for (int j = 0; j < 4; j++)
	memset (p[j] = HeapAlloc (GetProcessHeap (), 0, 144), 0x44, 144);
      for (int j = 0; j < 4; j++)
	HeapFree (GetProcessHeap (), 0, p[j]);
#endif
    }
  sleep (1);
  printf ("%d expirations, %d with a wrong value\n", hits, wrong);
  _exit (wrong != 0);
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t pid = fork ();
  if (!pid)
    child ();
  int status = -1, r = 0;
  for (int i = 0; i < 200 && !(r = waitpid (pid, &status, WNOHANG)); i++)
    usleep (100000);
  if (r == pid && status == 0)
    puts ("ok: the child ended normally");
  else if (r == pid)
    printf ("BUG: the child ended with status 0x%x, expected 0\n", status);
  else
    {
      puts ("BUG: the child hangs, expected that it ends");
      kill (pid, SIGKILL);
    }
  _exit (0);
}
