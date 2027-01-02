/* The signal of mq_notify() has si_code SI_QUEUE instead of SI_MESGQ. */
#include "common.h"
static volatile int code = 999;
static void handler (int s, siginfo_t *si, void *u) { code = si->si_code; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_sigaction = handler, .sa_flags = SA_SIGINFO };
  struct sigevent ev = { .sigev_notify = SIGEV_SIGNAL, .sigev_signo = SIGUSR1 };
  sigaction (SIGUSR1, &sa, NULL);
  mqd_t m = make ("/sicode", 4, 64, 0);
  mq_notify (m, &ev);
  mq_send (m, "x", 1, 0);
  usleep (200000);
  printf ("%s: si_code %d, expected %d (SI_MESGQ), SI_QUEUE is %d\n", code == SI_MESGQ ? "ok" : "BUG", code, SI_MESGQ, SI_QUEUE);
  mq_unlink ("/sicode");
}
