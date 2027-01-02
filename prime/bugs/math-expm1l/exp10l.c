/* math.h declares exp10l() and pow10l() with float instead of long double, so a
   call passes a wrong kind of argument, and the DLL takes it for an address.  */
#include <math.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int
main (void)
{
  int status;

  setvbuf (stdout, NULL, _IONBF, 0);
  if (!fork ())
    {
      volatile long double x = 2;
      long double r = exp10l (x);
      _exit (!(r > 99.9L && r < 100.1L));
    }
  wait (&status);
  printf ("%s: exp10l (2): sizeof result %d, signal %d, exit status %d, expected %d, 0, 0\n",
	  status || sizeof (exp10l (0)) != sizeof (long double) ? "BUG" : "ok",
	  (int) sizeof (exp10l (0)), WTERMSIG (status), WEXITSTATUS (status),
	  (int) sizeof (long double));
  return 0;
}
