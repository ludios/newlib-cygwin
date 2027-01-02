/* glob() needs time exponential in the number of stars, and no signal but
   SIGKILL ends it meanwhile. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <glob.h>
#include <fnmatch.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

static int
wait_for (pid_t pid, int secs)
{
  int status;
  for (int i = 0; i < secs * 10; i++)
    {
      if (waitpid (pid, &status, WNOHANG) == pid)
	return 1;
      usleep (100000);
    }
  return 0;
}

static void
test (int which, const char *pattern, const char *name)
{
  pid_t pid = fork ();
  if (!pid)
    {
      glob_t g;
      if (which)
	fnmatch (pattern, name, 0);
      else
	glob (pattern, 0, NULL, &g);
      _exit (0);
    }
  int returned = wait_for (pid, 8);
  int killed = 1;
  if (!returned)
    {
      kill (pid, SIGINT);
      killed = wait_for (pid, 4);
      kill (pid, SIGKILL);
      wait_for (pid, 4);
    }
  printf ("%s: %s (\"%s\") %s within 8 s%s; expected: returns at once\n",
	  returned ? "ok" : which ? "info" : "BUG", which ? "fnmatch" : "glob", pattern,
	  returned ? "returned" : "didn't return",
	  killed ? "" : ", and SIGINT didn't end it");
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char dir[] = "globXXXXXX";
  mkdtemp (dir);
  chdir (dir);
  char name[101] = "";
  memset (name, '-', 100);
  close (open (name, O_CREAT | O_RDWR, 0666));
  const char *pattern = "*-*-*-*-*-*-*-*-*-*.txt";
  test (0, pattern, name);
  test (1, pattern, name);
  unlink (name);
  chdir ("..");
  rmdir (dir);
  return 0;
}
