/* strptime() on input that doesn't match "%F", "%D", "%x", "%c", with a struct
   tm that the program has not initialized. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *fmts[] = { "%F", "%D", "%x", "%c", "%Y-%m-%d" };
  for (int i = 0; i < 5; i++)
    {
      pid_t pid = fork ();
      if (pid == 0)
	{
	  struct tm tm;
	  memset (&tm, 0x55, sizeof tm);	/* what malloc() or the stack might contain */
	  tm.tm_year = 124;
	  char *end = strptime ("hello", fmts[i], &tm);
	  _exit (end ? 2 : 0);
	}
      int status;
      waitpid (pid, &status, 0);
      if (WIFSIGNALED (status))
	printf ("BUG: strptime (\"hello\", \"%s\", &tm) crashes with signal %d, expected NULL\n", fmts[i], WTERMSIG (status));
      else
	printf ("ok: strptime (\"hello\", \"%s\", &tm) returned %s\n", fmts[i], WEXITSTATUS (status) ? "not NULL" : "NULL");
    }
  struct tm tm;
  memset (&tm, 0, sizeof tm);
  tm.tm_year = 0x7ffffff0 - 1900;
  struct timespec a, b;
  clock_gettime (CLOCK_MONOTONIC, &a);
  char *end = strptime ("hello", "%F", &tm);
  clock_gettime (CLOCK_MONOTONIC, &b);
  double t = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
  printf ("%s: with a large old tm_year, it returned %s after %.3f s, expected at once\n", t > 1 ? "BUG" : "ok", end ? end : "NULL", t);
}
