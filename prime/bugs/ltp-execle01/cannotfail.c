/* Runs the unchanged test execle01.c, and looks at what its execle() does:

   real:    Cygwin's execle(), but record the errno if it returns, which it only
	    does if it couldn't run the program
   broken:  an execle() that never runs anything and always fails with ENOSYS
   crash:   an execle() that crashes

   The test ought to run a program with the real one, and to fail with the other
   two.  Needs in CC_ARGS:
     -iquote /src/winsup/testsuite/libltp/include
     /src/winsup/testsuite/libltp/lib/{tst_res,tst_sig,tst_tmpdir,parse_opts,rmobj}.c */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

enum { REAL, BROKEN, CRASH };
static int mode;
static int *failed_errno;		/* shared with all children */

static int
watched_execle (const char *path, const char *arg0, void *null, char **envp)
{
  if (mode == CRASH)
    *(volatile int *) 0 = 1;
  if (mode == BROKEN)
    errno = ENOSYS;
  else
    execle (path, arg0, null, envp);
  *failed_errno = errno;
  return -1;
}

#define main test_main
#define execle watched_execle
#include "/src/winsup/testsuite/winsup.api/ltp/execle01.c"
#undef execle
#undef main

/* Run the whole test in a child.  Return its exit status. */
static int
run_test (int new_mode)
{
  char *args[] = { "execle01", NULL };
  int test_status;

  mode = new_mode;
  *failed_errno = 0;
  fflush (stdout);
  if (fork () == 0)
    exit (test_main (1, args));
  wait (&test_status);
  return test_status;
}

int
main ()
{
  static const char *names[] = { "real", "broken", "crashing" };

  setvbuf (stdout, NULL, _IONBF, 0);
  failed_errno = mmap (NULL, 4096, PROT_READ | PROT_WRITE,
		       MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  for (int i = REAL; i <= CRASH; i++)
    {
      int test_status = run_test (i);
      int passed = test_status == 0;
      int bug = i == REAL ? *failed_errno != 0 : passed;

      printf ("%s: with a %s execle(), which %s%s, the test %s (status %#x), "
	      "expected: %s\n", bug ? "BUG" : "ok", names[i],
	      i == CRASH ? "got SIGSEGV" : *failed_errno ? "failed: "
							 : "ran the program",
	      *failed_errno ? strerror (*failed_errno) : "",
	      passed ? "passes" : "fails", test_status,
	      i == REAL ? "it runs a program" : "the test fails");
    }
}
