/* If the input buffer overflows while write() waits, write() fails. */
#include "ser.h"
static void *overflow (void *arg)
{
  static char b[5000];
  usleep (500000);
  fcntl (peer, F_SETFL, O_RDWR | O_NONBLOCK);
  write (peer, b, sizeof b);
  sleep (1);
  tcflow (tty, TCOON);
  return NULL;
}
int main ()
{
  static char buf[5000];
  pthread_t th;
  start ();
  raw (tty, 1, 0);
  tcflow (tty, TCOOFF);
  pthread_create (&th, NULL, overflow, NULL);
  int n = write (tty, buf, 1000), e = errno;
  printf ("%s: 5000 bytes arrive during write(1000): write() = %s (expected: 1000)\n",
	  n == 1000 ? "ok" : "BUG", result (n, e));
  pthread_join (th, NULL);
  n = read (tty, buf, 5000), e = errno;
  printf ("%s: then read(5000) = %s (expected: the bytes that fit)\n", n > 0 ? "ok" : "BUG", result (n, e));
  return 0;
}
