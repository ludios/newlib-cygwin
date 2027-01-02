/* shmat() of several threads at the same time fails, as all of them choose the same address. */
#include "server.h"
#include <pthread.h>
#include <sched.h>
#define THREADS 3
#define ROUNDS 3000
static int ids[THREADS], failures, last_errno;
static volatile int arrived, round_no;
static void *thread (void *arg)
{
  int id = ids[(long) arg];
  for (int i = 0; i < ROUNDS; i++)
    {
      /* start all at the same time */
      if (__sync_add_and_fetch (&arrived, 1) == THREADS) { arrived = 0; __sync_fetch_and_add (&round_no, 1); }
      else while (round_no == i) sched_yield ();
      void *p = shmat (id, NULL, 0);
      if (p == (void *) -1)
	{ last_errno = errno; __sync_fetch_and_add (&failures, 1); }
      else
	shmdt (p);
    }
  return NULL;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server (NULL);
  pthread_t t[THREADS];
  for (long i = 0; i < THREADS; i++)
    {
      ids[i] = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0600);
      shmat (ids[i], NULL, 0);		/* stays attached */
    }
  for (long i = 0; i < THREADS; i++) pthread_create (&t[i], NULL, thread, (void *) i);
  for (int i = 0; i < THREADS; i++) pthread_join (t[i], NULL);
  printf ("%s: %d of %d calls of shmat() failed (last errno: %d); expected 0\n", failures ? "BUG" : "ok", failures, THREADS * ROUNDS, last_errno);
  for (int i = 0; i < THREADS; i++) shmctl (ids[i], IPC_RMID, 0);
  stop_server ();
  return 0;
}
