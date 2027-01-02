/* rename01 -c N runs N copies, as its comment says.  But it calls tst_sig()
   with NOFORK, so SIGCHLD counts as an unexpected signal: if a copy ends before
   the first process, that one fails.  */
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

#define main rename01_main
#include "/src/winsup/testsuite/winsup.api/ltp/rename01.c"
#undef main

int
main ()
{
  enum { RUNS = 10 };
  int failed = 0;

  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < RUNS; i++)
    {
      int status;
      pid_t pid = fork ();

      if (pid == 0)
	{
	  char *args[] = { "rename01", "-c", "4", "-i", "20", NULL };
	  setenv ("TOUTPUT", "NOPASS", 1);
	  rename01_main (5, args);
	}
      waitpid (pid, &status, 0);
      failed += status != 0;
    }
  printf ("%s: %d of %d runs of rename01 -c 4 -i 20 failed (expected: 0)\n",
	  failed ? "BUG" : "ok", failed, RUNS);
  return 0;
}
