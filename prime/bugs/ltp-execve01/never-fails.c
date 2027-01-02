/* The test ltp/execve01 passes even if execve() doesn't work at all.

   This contains the unchanged source of execve01, and runs it with the real
   execve(), and with some that don't work.  Cygwin's "make check" and
   ./test-dll only look at the exit status of a test.

   ./run ltp-execve01/never-fails.c

   With -DFIXED added to CC_ARGS, it runs fixed.c instead, a corrected copy. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "test.h"		/* this undefines execve */

static int mode;

static int
test_execve (const char *path, char *const argv[], char *const envp[])
{
  switch (mode)
    {
    case 1:			/* as if it weren't implemented */
      errno = ENOSYS;
      break;
    case 2:			/* the program is missing */
      execve ("/usr/bin/no-such-program", argv, envp);
      break;
    case 3:			/* it runs the wrong program */
      execve ("/usr/bin/true", argv, envp);
      break;
    default:
      execve (path, argv, envp);
    }
  int error = errno;
  printf ("  execve() has returned: %s\n", strerror (error));
  errno = error;
  return -1;
}

#define execve test_execve
#define main test_main
#ifdef FIXED
#include "fixed.c"
#else
#include "/src/winsup/testsuite/winsup.api/ltp/execve01.c"
#endif
#undef main
#undef execve

static int
run_test (int value)
{
  int st;
  char *args[] = { "execve01", NULL };

  mode = value;
  pid_t child = fork ();
  if (child == 0)
    exit (test_main (1, args));
  if (child < 0 || waitpid (child, &st, 0) != child || !WIFEXITED (st))
    {
      printf ("cannot run the test\n");
      exit (2);
    }
  return WEXITSTATUS (st);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int real = run_test (0), enosys = run_test (1), enoent = run_test (2),
      wrong = run_test (3);
  printf ("%s exit status of execve01: %d with the real execve() (expected: 0), "
	  "%d if execve() always fails (expected: not 0), "
	  "%d if the program is missing (expected: not 0), "
	  "%d if execve() runs /usr/bin/true instead (expected: not 0)\n",
	  real == 0 && enosys && enoent && wrong ? "ok" : "BUG",
	  real, enosys, enoent, wrong);
  return 0;
}
