/* In a legacy console, tput rmcup doesn't bring the old screen back */
#include "legacy.h"
static void
run (const char *s)
{
  int status;
  pid_t pid = fork ();
  if (!pid)
    {
      execlp ("printf", "printf", s, NULL);
      _exit (1);
    }
  waitpid (pid, &status, 0);
}
static void
test (void)
{
  signal (SIGINT, SIG_IGN);
  out ("\033[H\033[J");
  int y = cursor ().Y;
  out ("hello\r\n");
  run ("\\033[?47h");
  run ("\\033[2J\\033[?47l");
  report ("%s: printf '\\033[?47h', then '\\033[2J\\033[?47l': the screen shows '%s' "
	  "(expected: 'hello')\n", strcmp (line (y), "hello") ? "BUG" : "ok",
	  line (y));
}
