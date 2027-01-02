/* execl01 -c N runs N copies at once.  They share one temporary directory,
   because setup() makes it before it forks, and each copy removes it.

   ./run ltp-execl01/copies.c  */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

#ifndef EXECL01
#define EXECL01 "/src/winsup/testsuite/winsup.api/ltp/execl01.c"
#endif
#define main test_main
#include EXECL01
#undef main

int
main (void)
{
  enum { RUNS = 10 };
  int failed = 0;

  setvbuf (stdout, NULL, _IONBF, 0);
  setenv ("TOUTPUT", "NOPASS", 1);
  for (int i = 0; i < RUNS; i++)
    {
      int st;
      char *args[] = { "execl01", "-c", "3", NULL };
      pid_t child = fork ();

      if (child == 0)
	exit (test_main (3, args));
      waitpid (child, &st, 0);
      failed += st != 0;
    }
  sleep (2);	/* The other copies may still be running.  */
  printf ("%s: %d of %d runs of execl01 -c 3 failed (expected: 0)\n",
	  failed ? "BUG" : "ok", failed, RUNS);
  return 0;
}
