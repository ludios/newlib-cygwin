/* semctl (GETALL) with the identifier that the next semaphore set will get, while
   another process replaces a set of 1 semaphore by one of 60. */
#include "server.h"
#include <sys/mman.h>
#include <time.h>

int
main (int argc, char **argv)
{
  start_server ();
  volatile int *next = mmap (NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  semctl (semget (IPC_PRIVATE, 1, 0600), 0, IPC_RMID);
  pid_t pids[9];
  for (int i = 0; i < 9; i++)
    if (!(pids[i] = fork ()))
      for (;;)
	if (i)
	  {
	    unsigned short v[60];
	    semctl (*next, 0, GETALL, (union semun) { .array = v });
	  }
	else
	  {
	    int id = semget (IPC_PRIVATE, 1, 0600);
	    *next = id + 0x10000;
	    semctl (id, 0, IPC_RMID);
	    id = semget (IPC_PRIVATE, 60, 0600);
	    semctl (id, 0, IPC_RMID);
	  }
  int status = 0, dead = 0, i;
  for (i = 0; i < 400 && !dead; i++)
    {
      usleep (100000);
      dead = waitpid (server, &status, WNOHANG) == server;
    }
  printf ("%s: cygserver %s after %.1f s (status %#x), expected: still runs\n",
	  dead ? "BUG" : "ok", dead ? "has died" : "still runs", i / 10., status);
  for (i = 0; i < 9; i++)
    kill (pids[i], SIGKILL);
  if (!dead)
    stop_server ();
}
