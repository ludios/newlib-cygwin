/* A signal that is pending for one thread swallows the same one for another */
#include <stdio.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>

static volatile int got;
static void h (int s) { got++; }
static void *blocker (void *a)
{
  sigset_t s; sigemptyset (&s); sigaddset (&s, SIGUSR1);
  pthread_sigmask (SIG_BLOCK, &s, NULL);
  *(volatile int *) a = 1;
  for (int i = 0; i < 60; i++) usleep (100000);
  return NULL;
}
static void *other (void *a)
{
  *(volatile int *) a = 1;
  for (int i = 0; i < 60; i++) usleep (100000);
  return NULL;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct sigaction sa = { .sa_handler = h };
  sigaction (SIGUSR1, &sa, NULL);
  pthread_t t, u;
  volatile int ready = 0, ready2 = 0;
  pthread_create (&t, NULL, blocker, (void *) &ready);
  pthread_create (&u, NULL, other, (void *) &ready2);
  while (!ready || !ready2) usleep (1000);
  pthread_kill (t, SIGUSR1);	/* stays pending, as t blocks it */
  usleep (100000);
  int r = pthread_kill (u, SIGUSR1);
  for (int i = 0; i < 20 && !got; i++) usleep (100000);
  printf ("%s: pthread_kill() to a thread that doesn't block SIGUSR1 returns %d, handler ran %d times within 2 s (expected 1)\n", got == 1 ? "ok" : "BUG", r, got);
  got = 0;
  kill (getpid (), SIGUSR1);
  for (int i = 0; i < 20 && !got; i++) usleep (100000);
  printf ("%s: kill (getpid (), SIGUSR1): handler ran %d times within 2 s (expected 1)\n", got == 1 ? "ok" : "BUG", got);
  return 0;
}
