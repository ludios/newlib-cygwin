/* read() returns 0 if another thread calls tcflush(). */
#include "ser.h"
static void *flush (void *arg)
{
  usleep (500000);
  tcflush (tty, TCIFLUSH);
  sleep (1);
  write (peer, "x", 1);
  return NULL;
}
int main ()
{
  char buf[100];
  pthread_t th;
  start ();
  raw (tty, 1, 1);
  pthread_create (&th, NULL, flush, NULL);
  int n = read (tty, buf, 10), e = errno;
  printf ("%s: VMIN 1, VTIME 1, another thread calls tcflush (TCIFLUSH), then a byte arrives: read() = %s (expected: 1)\n", n == 1 ? "ok" : "BUG", result (n, e));
  pthread_join (th, NULL);
  return 0;
}
