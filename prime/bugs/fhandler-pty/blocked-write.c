/* What other processes can do while one waits in write() after Ctrl+S */
#include "pt.h"
int main (void)
{
  start ();
  write (m, "\023", 1); usleep (100000);	/* Ctrl+S */
  pid_t w = fork ();
  if (w == 0) { write (s, "hello\n", 6); _exit (0); }
  usleep (500000);
  pid_t a = fork ();
  if (a == 0) { open (ptsname (m), O_RDWR | O_NOCTTY); _exit (0); }
  pid_t b = fork ();
  if (b == 0) { struct winsize size; ioctl (s, TIOCGWINSZ, &size); _exit (0); }
  int opened = wait_ms (a, 3000), asked = wait_ms (b, 3000), status;	/* this kills them */
  usleep (500000);
  bool killed = opened != -1 || waitpid (a, &status, WNOHANG) == a;
  result (opened == -1 || asked == -1, "open() of the terminal %s, TIOCGWINSZ %s (expected: both return), SIGKILL %s (expected: ends it)",
	  opened == -1 ? "hangs" : "returns", asked == -1 ? "hangs" : "returns", killed ? "ends it" : "has no effect");
  kill (w, SIGKILL);
  _exit (0);
}
