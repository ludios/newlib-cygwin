/* Two threads in system() at the same time must not leave SIGINT ignored. Runs on Linux, too. */
#include "run.h"
static void h (int s) { }
static void *one (void *a) { system ("sleep 1"); return 0; }
static void *two (void *a) { usleep (500000); system ("sleep 2"); return 0; }
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  signal (SIGINT, h);
  pthread_t t1, t2;
  pthread_create (&t1, 0, one, 0); pthread_create (&t2, 0, two, 0);
  pthread_join (t1, 0); pthread_join (t2, 0);
  struct sigaction q; sigaction (SIGINT, NULL, &q);
  printf ("%s after two overlapping calls of system(), SIGINT is %s (expected: handled)\n", q.sa_handler == h ? "ok " : "BUG", q.sa_handler == SIG_IGN ? "ignored" : q.sa_handler == h ? "handled" : "something else");
  return 0;
}
