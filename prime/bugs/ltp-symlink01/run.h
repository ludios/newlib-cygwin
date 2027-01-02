/* Runs symlink01.c, whose main() is symlink01_main(), in a child, prints its
   output, and counts the results whose line begins with TCID.  The program may
   define macros that replace system calls by broken ones before it includes the
   test.  */
#include <sys/wait.h>

static int
run (const char *tcid, int *passed)
{
  int p[2], n = 0, status;
  char line[3000];
  char *argv[] = { "symlink01", NULL };

  setvbuf (stdout, NULL, _IONBF, 0);
  pipe (p);
  pid_t pid = fork ();
  if (!pid)
    {
      dup2 (p[1], 1);
      close (p[0]);
      close (p[1]);
      symlink01_main (1, argv);
    }
  close (p[1]);
  FILE *f = fdopen (p[0], "r");
  while (fgets (line, sizeof line, f))
    if (!strncmp (line, tcid, strlen (tcid)))
      {
	printf ("  %s", line);
	n++;
	*passed += strstr (line, "  PASS  ") != NULL;
      }
  waitpid (pid, &status, 0);
  printf ("  exit status of symlink01: %d\n", WEXITSTATUS (status));
  return n;
}
