/* About 60 pairs of braces in a pattern overflow the stack in glob(). */
#include <glob.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static int
test (int n)
{
  pid_t pid = fork ();
  if (!pid)
    {
      char pattern[10000] = "nonexistent";
      for (int i = 0; i < n; i++)
	strcat (pattern, "{x}");
      glob_t g;
      glob (pattern, GLOB_BRACE, NULL, &g);
      _exit (42);
    }
  int status;
  waitpid (pid, &status, 0);
  return status;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int n, status;
  for (n = 10; n < 200; n += 10)
    if ((status = test (n)) != 42 << 8)
      break;
  printf ("%s: after glob () with %d * \"{x}\" and GLOB_BRACE, waitpid () got status 0x%x; expected: 0x2a00\n",
	  status != 42 << 8 ? "BUG" : "ok", n, status);
  return 0;
}
