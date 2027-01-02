/* A nonblocking write() waits until everything has been sent. */
#include "ser.h"
static void *resume (void *arg)
{
  sleep (3);
  tcflow (tty, TCOON);
  return NULL;
}
int main ()
{
  static char buf[20000];
  pthread_t th;
  start ();
  raw (tty, 1, 0);
  fcntl (tty, F_SETFL, O_RDWR | O_NONBLOCK);
  tcflow (tty, TCOOFF);		/* as after Ctrl+S or without CTS */
  pthread_create (&th, NULL, resume, NULL);
  alarm (1);
  double s = now ();
  int n = write (tty, buf, sizeof buf), e = errno;
  double d = now () - s;
  printf ("%s: O_NONBLOCK, output stopped for 3 s: write(20000) = %s after %.1f s (expected: at once, -1, EAGAIN or fewer bytes)\n",
	  d < 1 ? "ok" : "BUG", result (n, e), d);
  pthread_join (th, NULL);
  return 0;
}
