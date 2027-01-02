/* execvp() of a name that is longer than 32 KB must fail. Runs on Linux, too. */
#include "run.h"
static void l (size_t n)
{
  char *name = malloc (n + 1); memset (name, 'A', n); name[n] = 0;
  char *av[] = { "x", NULL };
  pid_t p = fork ();
  if (!p) { execvp (name, av); _exit (errno); }
  int st; waitpid (p, &st, 0);
  printf ("%s execvp() of a name with %zu characters: ", WIFEXITED (st) && WEXITSTATUS (st) == ENAMETOOLONG ? "ok " : "BUG", n);
  if (WIFSIGNALED (st)) printf ("process killed by \"%s\"", strsignal (WTERMSIG (st)));
  else if (WEXITSTATUS (st) == 127) printf ("process died with status 127, execvp() didn't return");
  else printf ("%s", strerror (WEXITSTATUS (st)));
  printf (" (expected: %s)\n", strerror (ENAMETOOLONG));
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  l (33000); l (1000000);
  return 0;
}
