/* sem_ctime after SETVAL and SETALL */
#include "server.h"

static long
ctim (int id)
{
  struct semid_ds ds;
  semctl (id, 0, IPC_STAT, (union semun) { .buf = &ds });
  return ds.sem_ctime;
}

int
main (void)
{
  start_server ();
  int id = semget (IPC_PRIVATE, 1, 0600);
  unsigned short v[1] = { 2 };
  long a = ctim (id);
  sleep (2);
  semctl (id, 0, SETVAL, (union semun) { .val = 1 });
  long b = ctim (id);
  sleep (2);
  semctl (id, 0, SETALL, (union semun) { .array = v });
  long c = ctim (id);
  printf ("%s: sem_ctime grew by %ld s with SETVAL and %ld s with SETALL, each 2 s later, expected about 2 and 2\n",
	  b > a && c > b ? "ok" : "BUG", b - a, c - b);
  semctl (id, 0, IPC_RMID);
  stop_server ();
}
