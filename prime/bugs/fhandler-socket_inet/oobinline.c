/* With SO_OOBINLINE, an urgent byte is normal data that can be read */
#include "net.h"
static int p[2];
static void alarmed (int s) { }
static void *urgent (void *x) { usleep (500000); send (p[1], "!", 1, MSG_OOB); return NULL; }
int main (void)
{
  int on = 1;
  char c[4];
  pthread_t t;
  struct sigaction sa = { .sa_handler = alarmed };
  INIT;
  sigaction (SIGALRM, &sa, NULL);
  tcp_pair (p);
  setsockopt (p[0], SOL_SOCKET, SO_OOBINLINE, &on, sizeof on);
  struct pollfd f = { p[0], POLLIN };
  pthread_create (&t, NULL, urgent, NULL);
  int n = poll (&f, 1, 3000);
  printf ("%s: poll(POLLIN) = %d, expected 1\n", n == 1 ? "ok" : "BUG", n);
  recv (p[0], c, 1, MSG_DONTWAIT);
  pthread_create (&t, NULL, urgent, NULL);
  alarm (4);
  n = recv (p[0], c, 1, 0);
  printf ("%s: recv() = %d, %s; expected 1 at once\n", n == 1 ? "ok" : "BUG", n, n < 0 ? strerror (errno) : "");
}
