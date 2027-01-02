/* An interval timer expires while another SIGALRM is pending.  */
#include <signal.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static volatile int hits;
static void on_alarm (int sig) { hits++; }

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGALRM, on_alarm);
  sigset_t set, old;
  sigemptyset (&set);
  sigaddset (&set, SIGALRM);
  struct itimerval it = {{0, 50000}, {0, 50000}};

  sigprocmask (SIG_BLOCK, &set, &old);
  kill (getpid (), SIGALRM);
  setitimer (ITIMER_REAL, &it, NULL);
  usleep (200000);
  sigprocmask (SIG_SETMASK, &old, NULL);
  hits = 0;
  for (struct timespec ts = {1, 0}; nanosleep (&ts, &ts); );
  printf ("%s: kill() while blocked: then %d signals of the 50 ms timer in 1 s, expected about 20\n",
	  hits > 2 ? "ok" : "BUG", hits);
  return 0;
}
