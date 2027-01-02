/* semget() with IPC_CREAT | IPC_EXCL and more semaphores than the set with this
   key has */
#include "server.h"

int
main (void)
{
  start_server ();
  key_t key = 0x123456c;
  int id = semget (key, 3, IPC_CREAT | 0600);
  int r = semget (key, 5, IPC_CREAT | IPC_EXCL | 0600), e = errno;
  printf ("%s: semget() with IPC_EXCL for a key that is used: %d (%s), expected -1 (%s)\n",
	  r == -1 && e == EEXIST ? "ok" : "BUG", r, strerror (e), strerror (EEXIST));
  semctl (id, 0, IPC_RMID);
  stop_server ();
}
