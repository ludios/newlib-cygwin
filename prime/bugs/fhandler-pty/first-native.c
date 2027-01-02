/* A terminal is busy for 2 seconds while a program fills its output pipe and starts the first Windows program.  Then a key is typed. */
#include "term.h"
static void
prog (void)
{
  int st; char b[4096]; memset (b, 'o', sizeof b);
  fcntl (1, F_SETFL, O_RDWR | O_NONBLOCK);
  while (write (1, b, sizeof b) > 0);
  while (write (1, b, 1) > 0);
  fcntl (1, F_SETFL, O_RDWR);
  waitpid (cmd ("echo two"), &st, 0);
  dprintf (1, "\nTHE END\n"); sleep (1);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t t = fork ();
  if (t == 0)
    {
      pid_t pid = start_term (true, prog);
      sleep (2);
      write (m, "k", 1);
      talk_ms (10000, "THE END");
      kill (pid, SIGKILL);
      _exit (0);
    }
  int st = wait_ms (t, 15000); usleep (500000);
  bool killed = waitpid (t, NULL, WNOHANG) == t;
  result (st == -1, "the terminal's write() of a key %s (expected: returns)%s", st == -1 ? "hangs" : "returns", st == -1 && !killed ? ", and SIGKILL doesn't end it" : "");
  _exit (0);
}
