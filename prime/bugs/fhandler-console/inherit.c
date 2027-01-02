/* What poll() or read() has taken from a console can't be read by a child, or
   is read twice */
#include "con.h"
static void
test (void)
{
  char b[100] = {};
  int fds[2], status;
  struct pollfd p = { 0, POLLIN };
  signal (SIGINT, SIG_IGN);

  type ("hello\r");
  int n = poll (&p, 1, 3000);
  pid_t pid = fork ();
  if (!pid)
    {
      execlp ("timeout", "timeout", "--foreground", "2", "head", "-n1", NULL);
      _exit (1);
    }
  waitpid (pid, &status, 0);
  report ("%s: poll () = %d, then 'timeout 2 head -n1' ends with status %d "
	  "(expected: 0)\n", status ? "BUG" : "ok", n, WEXITSTATUS (status));
  tcflush (0, TCIFLUSH);
  n = poll (&p, 1, 0);
  if (n)
    (void) !read (0, b, 100);

  type ("hello\r");
  (void) !read (0, b, 1);
  pipe (fds);
  pid = fork ();
  if (!pid)
    {
      n = read (0, b, 100);
      write (fds[1], b, n);
      _exit (0);
    }
  waitpid (pid, &status, 0);
  n = read (fds[0], b, 100);
  poll (&p, 1, 500);
  fcntl (0, F_SETFL, O_NONBLOCK);
  ssize_t m = read (0, b, 100);
  report ("%s: the child read %d bytes, then the parent read %zd (expected: 5,"
	  " -1)\n", m == -1 ? "ok" : "BUG", n, m);
}
