/* Runs the unchanged ltp/execl01.c with the real execl(), then with a
   broken one, and looks at the exit status of the test.  Cygwin's "make check" and
   ./test-dll only look at that.

   ./run ltp-execl01/never-fails.c  */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static int broken;

static int
test_execl (const char *path, const char *arg, void *end)
{
  if (broken)
    errno = ENOSYS;
  else
    execl (path, arg, end);
  int error = errno;
  printf ("  execl (\"%s\") has returned: %s\n", path, strerror (error));
  errno = error;
  return -1;
}

#define execl test_execl
#define main test_main
#include "/src/winsup/testsuite/winsup.api/ltp/execl01.c"
#undef main
#undef execl

static int
run_test (int value)
{
  int st;
  char *args[] = { "execl01", NULL };

  broken = value;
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
  int real = run_test (0), fails = run_test (1);
  printf ("%s exit status of execl01: %d with the real execl() (expected: 0), "
	  "%d if execl() always fails (expected: not 0)\n",
	  real == 0 && fails ? "ok" : "BUG", real, fails);
  return 0;
}
