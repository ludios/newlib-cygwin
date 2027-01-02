/* The test execvp01 passes even if execvp() never executes anything.

   This runs the unchanged source of execvp01 with the real execvp(), with one
   that only returns an error, and with the real one while /usr/bin/test.exe is
   missing, as it is in the minimal Cygwin that "make check" uses.  Whoever runs
   the test only looks at its exit status.

   ./run ltp-execvp01/never-fails.c  */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "test.h"		/* of libltp; it undefines execvp, so include it first */

#ifndef SOURCE
#define SOURCE "/src/winsup/testsuite/winsup.api/ltp/execvp01.c"
#endif

static int broken;

static int
test_execvp (const char *file, char *const argv[])
{
  if (broken)
    errno = ENOSYS;		/* as if it weren't implemented */
  else
    execvp (file, argv);
  int error = errno;
  dprintf (1, "  execvp (\"%s\") has failed: %s\n", file, strerror (error));
  errno = error;
  return -1;
}

#define execvp test_execvp
#define main test_main
#include SOURCE
#undef main
#undef execvp

static int
run_test (void)
{
  int st;
  char *arguments[] = { "execvp01", NULL };
  pid_t child = fork ();
  if (child == 0)
    exit (test_main (1, arguments));
  if (child < 0 || waitpid (child, &st, 0) != child || !WIFEXITED (st))
    return -1;
  return WEXITSTATUS (st);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int real = run_test ();
  broken = 1;
  int enosys = run_test ();
  broken = 0;
  /* This only affects the private Cygwin.  */
  if (rename ("/usr/bin/test.exe", "/usr/bin/test-away.exe"))
    perror ("rename");
  int missing = run_test ();
  if (rename ("/usr/bin/test-away.exe", "/usr/bin/test.exe"))
    perror ("rename back");
  printf ("%s exit status of execvp01: %d with the real execvp() (expected: 0), "
	  "%d if execvp() always fails with ENOSYS (expected: 1), "
	  "%d if the program is missing (expected: 1)\n",
	  real == 0 && enosys == 1 && missing == 1 ? "ok" : "BUG",
	  real, enosys, missing);
  return 0;
}
