/* A timer that was never armed: timer_gettime() must return zeros.  */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  timer_t t[100];
  struct itimerspec it, set = {{1000, 0}, {1000, 0}}, old;
  int wrong = 0;
  for (int round = 0; round < 2; round++)
    {
      for (int i = 0; i < 100; i++)
	{
	  timer_create (CLOCK_MONOTONIC, NULL, &t[i]);
	  timer_gettime (t[i], &it);
	  if (it.it_value.tv_sec || it.it_value.tv_nsec
	      || it.it_interval.tv_sec || it.it_interval.tv_nsec)
	    if (!wrong++)
	      printf ("BUG: new timer: it_value {%ld, %ld}, it_interval {%ld, %ld}, expected zeros\n",
		      it.it_value.tv_sec, it.it_value.tv_nsec,
		      it.it_interval.tv_sec, it.it_interval.tv_nsec);
	  timer_settime (t[i], 0, &set, &old);
	  if (old.it_value.tv_sec || old.it_value.tv_nsec)
	    if (wrong++ < 2)
	      printf ("BUG: new timer: old it_value {%ld, %ld}, expected zeros\n",
		      old.it_value.tv_sec, old.it_value.tv_nsec);
	}
      for (int i = 0; i < 100; i++)
	timer_delete (t[i]);
    }
  printf ("%s: wrong for %d of 200 new timers\n", wrong ? "BUG" : "ok", wrong);
  return 0;
}
