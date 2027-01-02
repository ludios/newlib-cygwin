/* sem_wait() and a signal handler with SA_RESTART */
#include <stdio.h>
#include <errno.h>
#include <semaphore.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

static sem_t sem;
static void handler (int sig) { static int n; if (++n == 1) alarm (1); else sem_post (&sem); }

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_handler = handler, .sa_flags = SA_RESTART };
  sigaction (SIGALRM, &sa, NULL);
  sem_init (&sem, 0, 0);
  alarm (1);
  int r = sem_wait (&sem);
  printf ("%s: sem_wait() returned %d (%s), expected 0\n", r ? "BUG" : "ok", r, strerror (errno));
  return 0;
}
