/* A time limit in the far future overflows, and is over at once. */
#include "common.h"
#include <semaphore.h>
static void handler (int s) { }
static void result (const char *what, int n)
{
  int e = errno;
  alarm (0);
  printf ("%s: %s: %d, %s, expected EINTR after 2 s\n", n == -1 && e == EINTR ? "ok" : "BUG", what, n, strerror (e));
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char b[64];
  sem_t s;
  struct timespec ts = { LONG_MAX, 0 };
  struct sigaction sa = { .sa_handler = handler };
  sigaction (SIGALRM, &sa, NULL);
  mqd_t m = make ("/longmax", 1, 64, 0);
  alarm (2);
  result ("mq_timedreceive() until LONG_MAX", mq_timedreceive (m, b, sizeof b, NULL, &ts));
  mq_send (m, "x", 1, 0);
  alarm (2);
  result ("mq_timedsend() until LONG_MAX", mq_timedsend (m, "x", 1, 0, &ts));
  sem_init (&s, 0, 0);
  alarm (2);
  result ("sem_timedwait() until LONG_MAX", sem_timedwait (&s, &ts));
  mq_unlink ("/longmax");
}
