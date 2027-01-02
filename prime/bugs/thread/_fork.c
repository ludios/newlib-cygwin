/* The child of _Fork() must be able to wait.  (Cygwin skips the repair of its
   own objects, such as the event for cancelling the thread, so the handles in
   them are invalid or those of something else.) */
#include <stdio.h>
#include <time.h>
#include <sys/wait.h>
#include <unistd.h>

pid_t _Fork (void);

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int bad = 0;
  for (int i = 0; i < 20; i++)
    {
      int status = 0;
      pid_t pid = _Fork ();
      if (!pid)
	{
	  struct timespec ts = { 0, 300000000 }, a, b;
	  clock_gettime (CLOCK_MONOTONIC, &a);
	  int r = nanosleep (&ts, NULL);
	  clock_gettime (CLOCK_MONOTONIC, &b);
	  double d = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
	  _exit (r ? 1 : d < 0.28 ? 2 : 3);
	}
      waitpid (pid, &status, 0);
      if (status != 3 << 8)
	bad++;
    }
  printf ("%s: in %d of 20 children of _Fork(), nanosleep() didn't wait, expected 0\n",
	  bad ? "BUG" : "ok", bad);
  return 0;
}
