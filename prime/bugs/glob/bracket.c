/* glob() runs past the end of the pattern if it ends in "[]" or "[!]". */
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

static void
test (const char *pattern)
{
  int fd[2];
  pipe (fd);
  pid_t pid = fork ();
  if (!pid)
    {
      glob_t g;
      alarm (10);
      int ret = glob (pattern, GLOB_NOCHECK, NULL, &g);
      char buf[200];
      int n = snprintf (buf, sizeof buf, "returned %d, \"%s\"", ret,
			ret ? "" : g.gl_pathv[0]);
      write (fd[1], buf, n);
      _exit (0);
    }
  close (fd[1]);
  int status;
  waitpid (pid, &status, 0);
  char buf[200] = "";
  read (fd[0], buf, sizeof buf - 1);
  close (fd[0]);
  char want[100];
  snprintf (want, sizeof want, "returned 0, \"%s\"", pattern);
  if (WIFSIGNALED (status))
    snprintf (buf, sizeof buf, "killed by signal %d", WTERMSIG (status));
  printf ("%s: glob (\"%s\", GLOB_NOCHECK): %s; expected: %s\n",
	  strcmp (buf, want) ? "BUG" : "ok", pattern, buf, want);
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  test ("a[]");
  test ("[]");
  test ("[!]");
  test ("x[]y");
  test ("[][:alpha:]");
  return 0;
}
