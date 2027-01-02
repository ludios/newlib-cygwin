/* A back reference to a group that is repeated 0 times: regcomp() fails, or
   regexec() never returns, or finds a match.  */
#include "re.h"
#include <sys/wait.h>
#ifdef __CYGWIN__
#include <windows.h>
#include <sys/cygwin.h>
/* SIGKILL has no effect on a process that loops in the DLL.  */
#define kill(pid, sig) TerminateProcess (OpenProcess (PROCESS_TERMINATE, FALSE, cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid)), 1)
#endif
int main (void)
{
  START;
  static const struct { const char *re, *s; } t[] = { { "(a){0}a?\\1", "a" }, { "(a){0}x+\\1", "xx" }, { "(ab){0}(a?|b)\\1", "a" }, { "(b){0}b{1,2}\\1a?", "bb" } };
  for (int i = 0; i < sizeof t / sizeof *t; i++)
    {
      int status, n;
      pid_t pid = fork ();
      if (pid == 0) { check (U, t[i].re, E, t[i].s, -1, -1); _exit (0); }
      for (n = 0; n < 40 && waitpid (pid, &status, WNOHANG) == 0; n++) usleep (100000);
      if (n < 40) continue;
      printf ("BUG /%s/ on \"%s\": regexec() hasn't returned after 4 seconds, expected no match\n", t[i].re, t[i].s);
      kill (pid, SIGKILL);
      waitpid (pid, &status, 0);
    }
}
