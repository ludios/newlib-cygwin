/* The test execv01 passes even if execv() doesn't work at all.

   This contains the unchanged source of execv01, and runs it with the real
   execv(), and with some that don't work.  Cygwin's "make check" and
   ./test-dll only look at the exit status of a test.

   ./run ltp-execv01/never-fails.c  */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static int mode;

static int
test_execv (const char *path, char *const argv[])
{
  switch (mode)
    {
    case 1:			/* as if it weren't implemented */
      errno = ENOSYS;
      break;
    case 2:			/* as in "make check", which has no test.exe */
      execv ("/usr/bin/no-such-program", argv);
      break;
    default:
      execv (path, argv);
    }
  int error = errno;
  printf ("  execv() has returned: %s\n", strerror (error));
  errno = error;
  return -1;
}

#include "/src/winsup/testsuite/libltp/include/test.h" /* undefines execv */
#define execv test_execv
#define main test_main
#include "/src/winsup/testsuite/winsup.api/ltp/execv01.c"
#undef main
#undef execv

static int
run_test (int value)
{
  int st;
  char *args[] = { "execv01", NULL };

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
  int real = run_test (0), enosys = run_test (1), enoent = run_test (2);
  printf ("%s exit status of execv01: %d with the real execv() (expected: 0), "
	  "%d if execv() always fails (expected: not 0), "
	  "%d if the program is missing (expected: not 0)\n",
	  real == 0 && enosys && enoent ? "ok" : "BUG", real, enosys, enoent);
  return 0;
}
