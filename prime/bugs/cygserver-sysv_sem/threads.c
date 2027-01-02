/* One thread of a process calls semctl (GETALL).  Another one calls semop() to
   take two semaphores at once, one of which is never free, so that never changes
   anything.  So another process can always take the other semaphore.
   cygserver runs with -d, whose output makes it slower, and so the bug likelier. */
#include "server.h"
#include <pthread.h>
#include <time.h>

static int id;

static void *
take_both (void *arg)
{
  struct sembuf s[2] = { { 0, -1, IPC_NOWAIT }, { 1, -1, IPC_NOWAIT } };
  for (;;)
    if (!semop (id, s, 2))
      puts ("took both?");
  return 0;
}

static void *
get_all (void *arg)
{
  unsigned short v[2];
  for (;;)
    if (semctl (id, 0, GETALL, (union semun) { .array = v }))
      perror ("GETALL");
  return 0;
}

int
main (int argc, char **argv)
{
  pthread_t t;
  int n = 0, failed = 0;
  if (argc < 2 || strcmp (argv[1], "fast"))
    server_option = "-d";
  start_server ();
  id = semget (IPC_PRIVATE, 2, 0600);
  semctl (id, 0, SETVAL, (union semun) { .val = 1 });
  semctl (id, 1, SETVAL, (union semun) { .val = 0 });
  pid_t pid = fork ();
  if (!pid)
    {
      pthread_create (&t, 0, get_all, 0);
      if (argc < 3)
	pthread_create (&t, 0, get_all, 0);
      take_both (0);
    }
  time_t end = time (NULL) + 20;
  while (time (NULL) < end && !failed)
    {
      n++;
      if (op (id, 0, -1, IPC_NOWAIT))
	failed = errno;
      else
	op (id, 0, 1, 0);
    }
  printf ("%s: taking a free semaphore, try %d: %s, expected success\n",
	  failed ? "BUG" : "ok", n, strerror (failed));
  kill (pid, SIGKILL);
  waitpid (pid, NULL, 0);
  semctl (id, 0, IPC_RMID);
  stop_server ();
}
