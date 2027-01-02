/* A terminal emulator that has a console of its own */
#include "term.h"
static void prog (void) { int st; waitpid (cmd ("set /p x=ready& echo got"), &st, 0); dprintf (1, "THE END\n"); sleep (1); }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t t = fork ();
  if (t == 0)
    {
      FreeConsole (); AllocConsole (); ShowWindow (GetConsoleWindow (), SW_HIDE);
      HWND w = GetConsoleWindow ();
      pid_t pid = start_term (false, prog);
      talk_ms (10000, "ready");
      write (m, "\r", 1);
      talk_ms (5000, "THE END");
      result (w != GetConsoleWindow (), "the terminal's console window is %p, and %p after a key for a Windows program (expected: the same)", w, GetConsoleWindow ());
      kill (pid, SIGKILL);
      _exit (0);
    }
  wait_ms (t, 20000);
}
