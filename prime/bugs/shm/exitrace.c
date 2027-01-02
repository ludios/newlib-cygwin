/* A process that ends while one of its threads is in shmget() makes cygserver exit. */
#include "server.h"
#include <pthread.h>
#include <time.h>
static void *thread (void *arg)
{
  for (;;)
    {
      int id = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0600);
      if (id != -1) shmctl (id, IPC_RMID, 0);
    }
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server (NULL);
  int died = 0, i;
  time_t end = time (NULL) + 80;
  for (i = 1; time (NULL) < end && !died; i++)
    {
      pid_t pid = fork ();
      if (pid == 0)
	{
	  pthread_t t;
	  for (int j = 0; j < 8; j++) pthread_create (&t, NULL, thread, NULL);
	  usleep (i * 377 % 20000);
	  _exit (0);
	}
      waitpid (pid, NULL, 0);
      died = server_died ();
    }
  printf ("%s: after %d processes that ended during shmget(), cygserver %s (wait status 0x%x); expected: still runs\n", died ? "BUG" : "ok", i - 1, died ? "ended" : "runs", died);
  stop_server ();
  return 0;
}
