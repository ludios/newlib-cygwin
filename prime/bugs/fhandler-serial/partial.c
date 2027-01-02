/* write() fails with EINTR although it has sent something. */
#include "ser.h"
static volatile long total;
static void *reader (void *arg)
{
  char b[100];
  struct pollfd p = { peer, POLLIN };
  while (poll (&p, 1, 4000) > 0)
    {
      int n = read (peer, b, sizeof b);
      if (n <= 0)
	break;
      if (total < 500 && total + n >= 500)
	tcflow (tty, TCOOFF);
      total += n;
    }
  return NULL;
}
int main ()
{
  static char buf[40000];
  pthread_t th;
  start ();
  raw (tty, 1, 0);
  sigset_t set; sigemptyset (&set); sigaddset (&set, SIGALRM);
  pthread_sigmask (SIG_BLOCK, &set, NULL);
  pthread_create (&th, NULL, reader, NULL);
  pthread_sigmask (SIG_UNBLOCK, &set, NULL);
  alarm (2);
  int n = write (tty, buf, sizeof buf), e = errno;
  pthread_join (th, NULL);
  printf ("%s: output stopped, then SIGALRM: write(40000) = %s, but the other side got %ld bytes (expected: the number of bytes that were sent)\n",
	  n > 0 || !total ? "ok" : "BUG", result (n, e), total);
  tcflow (tty, TCOON);
  return 0;
}
