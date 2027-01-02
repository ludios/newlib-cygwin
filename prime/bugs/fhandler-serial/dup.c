/* VMIN and VTIME aren't shared with duplicates and other processes. */
#include "ser.h"
int main ()
{
  char buf[100];
  struct termios t;
  start ();
  raw (tty, 1, 0);
  int copy = dup (tty);
  raw (copy, 5, 0);
  tcgetattr (tty, &t);
  printf ("%s: VMIN set to 5 with a dup(): tcgetattr() says %d (expected: 5)\n", t.c_cc[VMIN] == 5 ? "ok" : "BUG", t.c_cc[VMIN]);
  write (peer, "x", 1);
  pid_t pid = send_later (0.5, "1234");
  int n = read (tty, buf, 10), e = errno;
  printf ("%s: read() = %s (expected: 5)\n", n == 5 ? "ok" : "BUG", result (n, e));
  waitpid (pid, NULL, 0);
  raw (tty, 0, 0);
  if (!fork ())
    { raw (tty, 1, 0); _exit (0); }	/* "stty raw min 1 <&3" */
  wait (NULL);
  tcgetattr (tty, &t);
  cfsetispeed (&t, B115200); cfsetospeed (&t, B115200);
  tcsetattr (tty, TCSANOW, &t);		/* "stty 115200 <&3" */
  pid = send_later (0.5, "1234");
  n = read (tty, buf, 10), e = errno;
  printf ("%s: VMIN set to 1 by a child, then only the speed changed: read() = %s (expected: 4)\n", n == 4 ? "ok" : "BUG", result (n, e));
  waitpid (pid, NULL, 0);
  return 0;
}
