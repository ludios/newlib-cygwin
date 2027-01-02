/* After a mq_timedreceive() has timed out once, nobody gets notified anymore. */
#include "common.h"
static volatile int got;
static void handler (int s) { got++; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char b[64];
  struct timespec ts;
  struct sigevent ev = { .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1 };
  signal (SIGUSR1, handler);
  mqd_t m = make ("/nwait", 4, 64, 0);
  mq_notify (m, &ev);
  mq_send (m, "x", 1, 0);
  usleep (100000);
  printf ("before the timeout: %d signal(s), expected 1\n", got);
  mq_receive (m, b, sizeof b, NULL);
  clock_gettime (CLOCK_REALTIME, &ts);
  ts.tv_sec++;
  int n = mq_timedreceive (m, b, sizeof b, NULL, &ts);
  printf ("mq_timedreceive: %d, %s\n", n, strerror (errno));
  mq_close (m);
  /* Another descriptor, to show that the queue itself is broken. */
  m = mq_open ("/nwait", O_RDWR);
  got = 0;
  n = mq_notify (m, &ev);
  mq_send (m, "x", 1, 0);
  usleep (500000);
  printf ("%s: after a timeout, mq_notify() returned %d, then %d signal(s) came, expected 1\n",
	  got == 1 ? "ok" : "BUG", n, got);
  mq_unlink ("/nwait");
}
