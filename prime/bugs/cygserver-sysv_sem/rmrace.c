/* Some processes create, use and remove semaphores of their own at the same time. */
#include "server.h"
#include <time.h>

enum { N = 5, PROCS = 6 };

static void
child (int n, time_t end)
{
  unsigned short v[N], w[N];
  for (int round = 1; time (NULL) < end; round++)
    {
      int id = semget (IPC_PRIVATE, N, 0600);
      if (id < 0)
	{
	  printf ("BUG: round %d: semget(): %s, though there is enough room\n", round, strerror (errno));
	  _exit (1);
	}
      for (int i = 0; i < N; i++)
	v[i] = n * 1000 + i;
      if (semctl (id, 0, SETALL, (union semun) { .array = v }))
	{ perror ("SETALL"); _exit (1); }
      for (int k = 0; k < 5; k++)
	{
	  int i = k % N;
	  if (op (id, i, 1, 0)) { perror ("semop"); _exit (1); }
	  v[i]++;
	}
      if (semctl (id, 0, GETALL, (union semun) { .array = w }))
	{ perror ("GETALL"); _exit (1); }
      if (memcmp (v, w, sizeof v))
	{
	  printf ("BUG: round %d: my semaphores have the values %d %d %d %d %d, expected %d %d %d %d %d\n",
		  round, w[0], w[1], w[2], w[3], w[4], v[0], v[1], v[2], v[3], v[4]);
	  _exit (1);
	}
      if (semctl (id, 0, IPC_RMID)) { perror ("IPC_RMID"); _exit (1); }
    }
  _exit (0);
}

int
main (int argc, char **argv)
{
  int bad = 0, status;
  start_server ();
  semctl (semget (IPC_PRIVATE, 1, 0600), 0, IPC_RMID);
  time_t end = time (NULL) + 20;
  for (int i = 1; i <= PROCS; i++)
    if (!fork ())
      child (i, end);
  for (int i = 0; i < PROCS; i++)
    {
      wait (&status);
      bad += !!status;
    }
  if (!bad)
    puts ("ok: nobody disturbed another one's semaphores, as expected");
  stop_server ();
}
