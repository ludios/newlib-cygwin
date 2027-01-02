#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
static sigjmp_buf jb;
static void h (int s) { siglongjmp (jb, 1); }
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)			/* started as error_start */
    {
      FILE *f = fopen ("/test/error_start.log", "a");
      fprintf (f, "started\n");
      return 0;
    }
  time_t t = time (NULL);
  signal (SIGSEGV, h);
  if (!sigsetjmp (jb, 1))
    *(volatile int *) 16 = 1;
  t = time (NULL) - t;
  int started = access ("/test/error_start.log", F_OK) == 0;
  unlink ("/test/error_start.log");
  printf ("%s: the program handled its SIGSEGV after %d s, the command of error_start was %sstarted\n", started || t > 5 ? "BUG" : "ok", (int) t, started ? "" : "not ");
  return 0;
}
