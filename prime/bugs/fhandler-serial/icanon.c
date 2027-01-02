/* With ICANON, read() returns 0 at once instead of waiting for a line. */
#include "ser.h"
int main ()
{
  char buf[100];
  struct termios t;
  start ();
  tcgetattr (tty, &t);
  t.c_lflag |= ICANON;
  tcsetattr (tty, TCSANOW, &t);
  pid_t pid = send_later (1, "hello\n");
  double s = now ();
  int n = read (tty, buf, 100), e = errno;
  printf ("%s: ICANON, \"hello\\n\" arrives after 1 s: read() = %s after %.1f s (expected: 1 to 6 after 1 s)\n",
	  n > 0 ? "ok" : "BUG", result (n, e), now () - s);
  waitpid (pid, NULL, 0);
  return 0;
}
