/* Re-arming 100 timers: does the number of open handles grow?  */
#include <signal.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <windows.h>

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  timer_t t[100];
  struct itimerspec it = {{1000, 0}, {1000, 0}};
  DWORD h0, h1;
  for (int i = 0; i < 100; i++)
    timer_create (CLOCK_MONOTONIC, NULL, &t[i]);
  for (int round = 0; round < 22; round++)
    {
      for (int i = 0; i < 100; i++)
	timer_settime (t[i], 0, &it, NULL);
      if (round == 1)
	GetProcessHandleCount (GetCurrentProcess (), &h0);
    }
  sleep (1);
  GetProcessHandleCount (GetCurrentProcess (), &h1);
  printf ("%s: 20 * 100 calls of timer_settime() opened %ld more handles, expected 0\n",
	  (int) (h1 - h0) > 100 ? "BUG" : "ok", (long) h1 - h0);
  return 0;
}
