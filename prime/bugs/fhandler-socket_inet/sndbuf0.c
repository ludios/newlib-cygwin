/* send() with SO_SNDBUF set to 0 */
#include "net.h"
int main (void)
{
  int p[2], zero = 0, status;
  INIT;
  tcp_pair (p);
  pid_t pid = fork ();
  if (!pid)
    {
      if (setsockopt (p[0], SOL_SOCKET, SO_SNDBUF, &zero, sizeof zero)) die ("SO_SNDBUF");
      ssize_t n = send (p[0], "x", 1, 0);
      printf ("send = %zd\n", n);
      _exit (0);
    }
  if (ended (pid, 5000, &status))
    return puts ("ok: send() returns"), 0;
  kill (pid, SIGKILL);
  printf ("BUG: send() of 1 byte doesn't return within 5 s after SO_SNDBUF = 0, expected 1; SIGKILL %s\n",
	  ended (pid, 3000, &status) ? "ends it" : "doesn't end it");
}
