/* The remaining time must never be negative.  */
#include <signal.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static void on_signal (int sig) { }

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGALRM, on_signal);
  timer_t t;
  struct itimerspec it, cur;
  timer_create (CLOCK_REALTIME, NULL, &t);
  clock_gettime (CLOCK_REALTIME, &it.it_value);
  it.it_value.tv_sec -= 3600;
  it.it_interval = (struct timespec) {0, 0};
  timer_settime (t, TIMER_ABSTIME, &it, NULL);
  timer_gettime (t, &cur);
  printf ("%s: absolute time 1 h ago: remaining {%ld, %ld}, expected not negative\n",
	  cur.it_value.tv_sec < 0 || cur.it_value.tv_nsec < 0 ? "BUG" : "ok",
	  cur.it_value.tv_sec, cur.it_value.tv_nsec);

  struct itimerval iv = {{0, 20000}, {0, 20000}}, ic;
  setitimer (ITIMER_REAL, &iv, NULL);
  long n = 0, neg = 0, min = 0;
  time_t end = time (NULL) + 3;
  while (time (NULL) < end)
    {
      getitimer (ITIMER_REAL, &ic);
      n++;
      if (ic.it_value.tv_sec < 0 || ic.it_value.tv_usec < 0)
	neg++;
      if (ic.it_value.tv_usec < min)
	min = ic.it_value.tv_usec;
    }
  printf ("%s: getitimer() on a 20 ms timer: %ld of %ld times negative, least tv_usec %ld, expected none\n",
	  neg ? "BUG" : "ok", neg, n, min);
  return 0;
}
