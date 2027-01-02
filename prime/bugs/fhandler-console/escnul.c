/* An escape sequence with a NUL byte ends the process that writes it to a
   console */
#include "con.h"
static void
check (const char *what, bool bash)
{
  int status;
  pid_t pid = fork ();
  if (!pid && bash)
    {
      execlp ("bash", "bash", "-c", "printf '\\033]0;title\\0'; exit 7", NULL);
      _exit (1);
    }
  else if (!pid)
    {
      write (1, "\033\0", 2);
      _exit (7);
    }
  waitpid (pid, &status, 0);
  report ("%s: %s: wait status %#x (expected: 0x700)\n",
	  status == 0x700 ? "ok" : "BUG", what, status);
}
static void
test (void)
{
  signal (SIGINT, SIG_IGN);
  check ("write (1, \"\\033\\0\", 2); _exit (7)", false);
  write (1, "\030\033c", 3);
  check ("bash -c \"printf '\\033]0;title\\0'; exit 7\"", true);
}
