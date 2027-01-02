/* Invalid pointers */
#include "server.h"

int
main (void)
{
  start_server ();
  int id = semget (IPC_PRIVATE, 1, 0600), e[5];
  void *bad = (void *) 4096;
  semop (id, bad, 1);
  e[0] = errno;
  semctl (id, 0, SETALL, (union semun) { .array = bad });
  e[1] = errno;
  semctl (id, 0, IPC_SET, (union semun) { .buf = bad });
  e[2] = errno;
  semctl (id, 0, GETALL, (union semun) { .array = bad });
  e[3] = errno;
  semctl (id, 0, IPC_STAT, (union semun) { .buf = bad });
  e[4] = errno;
  const char *names[] = { "semop()", "SETALL", "IPC_SET", "GETALL", "IPC_STAT" };
  for (int i = 0; i < 5; i++)
    printf ("%s: %s with an invalid pointer: %s, expected %s\n", e[i] == EFAULT ? "ok" : "BUG",
	    names[i], strerror (e[i]), strerror (EFAULT));
  semctl (id, 0, IPC_RMID);
  stop_server ();
}
