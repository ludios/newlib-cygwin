/* pipe10 forks a child, which reads from the pipe and reports the result.  But
   the parent calls exit (0) at once, without wait(), and only its exit status
   counts.  Run the real test with a read() that is broken in the child: it
   returns wrong data, fails, or hangs.  The test must fail (or hang, so that
   the time limit ends it) each time.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>

static const char *broken;

static ssize_t
broken_read (int fd, void *buf, size_t len)
{
  ssize_t ret = read (fd, buf, len);

  if (!strcmp (broken, "returns wrong data"))
    memset (buf, 'x', ret);
  else if (!strcmp (broken, "fails"))
    {
      errno = EIO;
      return -1;
    }
  else if (!strcmp (broken, "hangs"))
    sleep (8);
  return ret;
}

#define read broken_read
#define main pipe10_main
#ifdef __CYGWIN__
#include "/src/winsup/testsuite/winsup.api/ltp/pipe10.c"
#else
#include "pipe10.c"
#endif
#undef main
#undef read

/* Return the status of pipe10, or -1 if it hangs.  */
static int
run_test (const char *how, char *loops)
{
  int status = -1;
  pid_t pid = fork ();

  if (pid == 0)
    {
      char *args[] = { "pipe10", "-i", loops, NULL };
      broken = how;
      pipe10_main (3, args);
    }
  for (int i = 0; i < 50 && waitpid (pid, &status, WNOHANG) == 0; i++)
    usleep (100000);
  sleep (2);		/* for the output of its child */
  printf ("read() %s, %s round(s): status of pipe10: 0x%x\n\n", how, loops,
	  status);
  return status;
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int good = run_test ("works", "1");
  int data = run_test ("returns wrong data", "1");
  int data3 = run_test ("returns wrong data", "3");
  int error = run_test ("fails", "1");
  int hang = run_test ("hangs", "1");
  if (good)
    printf ("pipe10 fails even if read() works\n");
  printf ("%s: pipe10 %s if read() returns wrong data, %s if it fails, and %s "
	  "if it hangs (expected: never passes)\n",
	  data && data3 && error && hang ? "ok" : "BUG",
	  data && data3 ? "fails" : "passes", error ? "fails" : "passes",
	  hang ? "fails" : "passes");
  return 0;
}
