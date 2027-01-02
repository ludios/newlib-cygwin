/* The test winsup.api/ltp/getpgid01 always exits with status 0, whatever
   getpgid() does, so the testsuite always counts it as passed.

   This runs the repository's own getpgid01.c, with a getpgid() that is broken
   in several ways, and looks at the exit status, as the testsuite does.
   With an argument, it also shows what the test prints.

   ./run ltp-getpgid01/never-fails.c

   (-isystem puts the other test.h, of prime/tests, last.)  */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef TEST_FILE
#define TEST_FILE "/src/winsup/testsuite/winsup.api/ltp/getpgid01.c"
#endif

enum { WORKS, FAILS, WRONG, CRASHES, NMODES };
static const char *const what[] = { "works", "always fails with EPERM",
				    "returns a wrong ID if its argument isn't 0",
				    "crashes if its argument isn't 0" };
static int mode;

static pid_t
test_getpgid (pid_t pid)
{
  if (mode == FAILS)
    {
      errno = EPERM;
      return -1;
    }
  if (pid && mode == WRONG)
    return getpgid (pid) + 1;
  if (pid && mode == CRASHES)
    raise (SIGSEGV);
  return getpgid (pid);
}

/* The library of the tests, and the test.  */
#include "/src/winsup/testsuite/libltp/lib/tst_res.c"
#undef MAXMESG
#include "/src/winsup/testsuite/libltp/lib/tst_sig.c"
#include "/src/winsup/testsuite/libltp/lib/parse_opts.c"
#define getpgid test_getpgid
#define main getpgid01_main
#define TCID getpgid01_TCID
#include TEST_FILE
#undef main
#undef TCID
char *TCID = "getpgid01";

int
main (int argc, char **argv)
{
  int undetected = 0;

  setvbuf (stdout, NULL, _IONBF, 0);
  for (mode = 0; mode < NMODES; mode++)
    {
      int status;
      pid_t pid = fork ();
      if (pid == 0)
	{
	  char *args[] = { "getpgid01", NULL };
	  if (argc == 1)
	    {
	      int fd = open ("/dev/null", O_WRONLY);
	      dup2 (fd, 1);
	      dup2 (fd, 2);
	    }
	  optind = 1;
	  exit (getpgid01_main (1, args));
	}
      waitpid (pid, &status, 0);
      printf ("getpgid() %s: getpgid01 ended with status 0x%x\n", what[mode],
	      status);
      if (mode != WORKS && status == 0)
	undetected++;
    }
  if (undetected)
    printf ("BUG: getpgid01 exited with 0 (passed) for %d of %d broken"
	    " getpgid()s, expected 0 of %d\n", undetected, NMODES - 1,
	    NMODES - 1);
  else
    puts ("ok: getpgid01 fails if getpgid() is broken");
  return undetected != 0;
}
