/* pipe10 should check that the child reads everything that the parent has
   written.  But it accepts each count from 0 on, and then only compares that
   many bytes.  Run the real test with a read() in the child that returns only 5
   bytes or none at all, and with a write() that writes nothing.  Its child must
   report a failure each time.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>

static int read_limit = 1000, write_limit = 1000;

static ssize_t
broken_read (int fd, void *buf, size_t len)
{
  ssize_t ret = read_limit ? read (fd, buf, len < read_limit ? len : read_limit)
			   : 0;
  fprintf (stderr, "(read() of %zu bytes returns %zd)\n", len, ret);
  return ret;
}

static ssize_t
broken_write (int fd, const void *buf, size_t len)
{
  return write_limit ? write (fd, buf, len) : 0;
}

#define read broken_read
#define write broken_write
#define main pipe10_main
#ifdef __CYGWIN__
#include "/src/winsup/testsuite/winsup.api/ltp/pipe10.c"
#else
#include "pipe10.c"
#endif
#undef main
#undef read
#undef write

/* Return whether the child of pipe10 says that all is well.  */
static int
passes (int rlimit, int wlimit)
{
  int out[2];
  char buf[1000];
  ssize_t n, len = 0;

  pipe (out);
  pid_t pid = fork ();
  if (pid == 0)
    {
      char *args[] = { "pipe10", NULL };
      dup2 (out[1], 1);
      close (out[0]);
      close (out[1]);
      read_limit = rlimit;
      write_limit = wlimit;
      pipe10_main (1, args);
    }
  close (out[1]);
  while ((n = read (out[0], buf + len, sizeof buf - 1 - len)) > 0)
    len += n;
  buf[len] = '\0';
  close (out[0]);
  waitpid (pid, NULL, 0);
  printf ("%s\n", buf);
  return strstr (buf, "PASS") && !strstr (buf, "FAIL") && !strstr (buf, "BROK");
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (!passes (1000, 1000))
    printf ("pipe10 fails even if nothing is broken\n");
  int five = passes (5, 1000), none = passes (0, 1000), write0 = passes (1000, 0);
  printf ("%s: pipe10 reports %s if read() returns 5 of 26 bytes, %s if it "
	  "returns 0, %s if write() returns 0 (expected: never PASS)\n",
	  five || none || write0 ? "BUG" : "ok", five ? "PASS" : "a failure",
	  none ? "PASS" : "a failure", write0 ? "PASS" : "a failure");
  return 0;
}
