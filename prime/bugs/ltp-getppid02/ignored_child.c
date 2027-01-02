/* Runs the unchanged ltp/getppid02.c with a getppid() that is broken on
   purpose, and with the real one, and looks at the exit status of the test.
   Cygwin's "make check" and ./test-dll only look at that.

   The second -isystem is there because the test wants the test.h of libltp,
   not that of prime/tests:

   CC_ARGS="-isystem /src/winsup/testsuite/libltp/include \
     -isystem /src/prime/tests \
     /build/x86_64-pc-cygwin/winsup/testsuite/libltp.a" \
     ./run ltp-getppid02/ignored_child.c  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static int result;	/* What the broken getppid() returns; 0: the real pid */

static pid_t
test_getppid (void)
{
  return result ?: getppid ();
}

#define getppid test_getppid
#define main test_main
#include "/src/winsup/testsuite/winsup.api/ltp/getppid02.c"
#undef main
#undef getppid

static int
run_test (int value)
{
  int status;
  char *args[] = { "getppid02", NULL };

  result = value;
  pid_t pid = fork ();
  if (pid == 0)
    exit (test_main (1, args));
  if (pid < 0 || waitpid (pid, &status, 0) != pid || !WIFEXITED (status))
    {
      printf ("cannot run the test\n");
      exit (2);
    }
  return WEXITSTATUS (status);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int right = run_test (0), wrong = run_test (99999), error = run_test (-1);
  printf ("%s exit status of getppid02: %d with a right getppid() (expected 0), "
	  "%d if it returns a wrong pid, %d if it returns -1 (expected: not 0)\n",
	  right == 0 && wrong && error ? "ok" : "BUG", right, wrong, error);
  return 0;
}
