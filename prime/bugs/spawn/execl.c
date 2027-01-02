/* execl() with more than 1023 arguments that fails. Runs on Linux, too. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/wait.h>
#define A10 "a","a","a","a","a","a","a","a","a","a"
#define A100 A10,A10,A10,A10,A10,A10,A10,A10,A10,A10
#define A1000 A100,A100,A100,A100,A100,A100,A100,A100,A100,A100
static void t (const char *what, int st)
{
  if (WIFSIGNALED (st)) printf ("BUG %s() of a missing program with 1100 arguments: killed by %s (expected ENOENT)\n", what, strsignal (WTERMSIG (st)));
  else printf ("%s %s() of a missing program with 1100 arguments: %s (expected ENOENT)\n", WEXITSTATUS (st) == ENOENT ? "ok " : "BUG", what, strerror (WEXITSTATUS (st)));
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int st;
  pid_t p = fork ();
  if (!p) { execl ("/nonexistent", "sh", "-c", "exit $#", "x", A1000, A100, NULL); _exit (errno); }
  waitpid (p, &st, 0); t ("execl", st);
  p = fork ();
  if (!p) { execlp ("/nonexistent", "sh", "-c", "exit $#", "x", A1000, A100, NULL); _exit (errno); }
  waitpid (p, &st, 0); t ("execlp", st);
  return 0;
}
