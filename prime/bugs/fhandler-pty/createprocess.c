/* CreateProcess() without inheriting handles, in a program that was started in a terminal */
#include "term.h"
static char **args;
static void prog (void) { execl (args[0], args[0], "child", NULL); }
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  args = argv;
  if (argc > 1)
    {
      for (int inherit = 1; inherit >= 0; inherit--)
	{
	  STARTUPINFOA si = { .cb = sizeof si };
	  PROCESS_INFORMATION pi;
	  char c[100];
	  sprintf (c, "cmd.exe /c echo inherit%d", inherit);
	  CreateProcessA (NULL, c, NULL, NULL, inherit, 0, NULL, NULL, &si, &pi);
	  WaitForSingleObject (pi.hProcess, 5000);
	}
      usleep (500000); printf ("THE END\n"); sleep (1);
      return 0;
    }
  pid_t p = start_term (false, prog);
  talk_ms (15000, "THE END");
  bool yes = strstr (out, "inherit1"), no = strstr (out, "inherit0");
  result (!no, "output of a program from CreateProcess (..., TRUE, ...): %s, FALSE: %s (expected: both arrive)", yes ? "arrives" : "lost", no ? "arrives" : "lost");
  kill (p, SIGKILL);
}
