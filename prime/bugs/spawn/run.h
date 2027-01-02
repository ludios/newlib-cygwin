#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <fcntl.h>
#include <signal.h>
#include <pthread.h>
#include <sys/wait.h>
#include <sys/stat.h>
/* Calls FUNC (PATH) in a child and prints what came of it. */
static void t (const char *what, int (*func) (const char *, char *const *), const char *path, int expect)
{
  int pp[2]; pipe (pp);
  pid_t p = fork ();
  if (!p)
    {
      char *av[] = { "sh", "-c", "exit 42", NULL };
      fcntl (pp[1], F_SETFD, FD_CLOEXEC); alarm (25);
      func (path, av);
      int e = errno; write (pp[1], &e, sizeof e); _exit (1);
    }
  close (pp[1]);
  int st, e = 0; read (pp[0], &e, sizeof e); close (pp[0]); waitpid (p, &st, 0);
  printf ("%s %s: ", !WIFSIGNALED (st) && e == expect ? "ok " : "BUG", what);
  if (WIFSIGNALED (st)) printf ("killed by \"%s\"", strsignal (WTERMSIG (st)));
  else if (e) printf ("%s", strerror (e));
  else printf ("was run, exit status %d", WEXITSTATUS (st));
  printf (" (expected: %s)\n", expect ? strerror (expect) : "is run");
}
static void file (const char *name, const char *text, int mode)
{
  unlink (name); FILE *f = fopen (name, "w"); fputs (text, f); fclose (f); chmod (name, mode);
}
