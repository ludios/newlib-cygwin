/* Runs regcomp() and regexec() in a child process, and compares the result.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <regex.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/mman.h>
#define E REG_EXTENDED
#define I REG_ICASE
#define U "en_US.UTF-8"
#define START setvbuf (stdout, NULL, _IONBF, 0)
#ifdef __CYGWIN__
#include <windows.h>
#include <sys/cygwin.h>
/* SIGKILL has no effect on a process that loops in the DLL.  */
#define kill_it(pid) TerminateProcess (OpenProcess (PROCESS_TERMINATE, FALSE, cygwin_internal (CW_CYGWIN_PID_TO_WINPID, pid)), 1)
#else
#define kill_it(pid) kill (pid, SIGKILL)
#endif
/* Waits for a child for at most 4 seconds, and returns what happened to it, or NULL.  */
static const char *wait_for (pid_t pid)
{
  static char what[100]; int st, n;
  for (n = 0; n < 40; n++)
    {
      if (waitpid (pid, &st, WNOHANG) == pid)
	{
	  if (WIFSIGNALED (st)) sprintf (what, "killed by signal %d", WTERMSIG (st));
	  else if (WEXITSTATUS (st)) sprintf (what, "crashed, exit status %d", WEXITSTATUS (st));
	  else return NULL;
	  return what;
	}
      usleep (100000);
    }
  kill (pid, SIGTERM); kill (pid, SIGKILL); usleep (500000);
  n = waitpid (pid, &st, WNOHANG) == pid;
  sprintf (what, "never returns%s", n ? "" : ", SIGKILL doesn't end it");
  if (!n) { kill_it (pid); waitpid (pid, &st, 0); }
  return what;
}
/* Prints the offsets of the first N matches; WANT is "0-3 0-1", "no match" etc.
   The string is in a copy that is followed by AFTER.  */
static void check_after (const char *loc, const char *re, int flags, const char *s, const char *after, int eflags, int n, const char *want)
{
  int p[2]; char got[200] = "";
  if (!setlocale (LC_ALL, loc)) { printf ("no locale %s\n", loc); return; }
  pipe (p);
  pid_t pid = fork ();
  if (pid == 0)
    {
      regex_t r; regmatch_t m[10]; char out[200] = "", buf[1000] = "";
      strcpy (buf, s); strcpy (buf + strlen (s) + 1, after);
      int rc = regcomp (&r, re, flags);
      if (rc) { strcpy (out, "regcomp: "); regerror (rc, &r, out + 9, 99); }
      else if ((rc = regexec (&r, buf, n, m, eflags))) strcpy (out, rc == REG_NOMATCH ? "no match" : "error");
      else for (int i = 0; i < n; i++) sprintf (out + strlen (out), "%s%d-%d", i ? " " : "", (int) m[i].rm_so, (int) m[i].rm_eo);
      write (p[1], out, strlen (out)); _exit (0);
    }
  const char *what = wait_for (pid);
  close (p[1]); if (what) strcpy (got, what); else read (p[0], got, sizeof got - 1); close (p[0]);
  printf ("%s /%s/%s on \"%s\": %s, expected %s\n", strcmp (got, want) ? "BUG" : "ok ", re, flags & REG_ICASE ? "i" : "", s, got, want);
}
#define check(loc, re, flags, s, n, want) check_after (loc, re, flags, s, "", 0, n, want)
