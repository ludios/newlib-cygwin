/* SETALL with a value that is too large */
#include "server.h"

int
main (void)
{
  start_server ();
  int id = semget (IPC_PRIVATE, 3, 0600);
  unsigned short v[3] = { 1, 2, 3 }, bad[3] = { 7, 8, 40000 }, w[3];
  semctl (id, 0, SETALL, (union semun) { .array = v });
  int r = semctl (id, 0, SETALL, (union semun) { .array = bad }), e = errno;
  semctl (id, 0, GETALL, (union semun) { .array = w });
  printf ("%s: SETALL of 7 8 40000: %d (%s), then the values are %d %d %d, expected -1 (%s) and 1 2 3\n",
	  memcmp (v, w, sizeof v) ? "BUG" : "ok", r, strerror (e), w[0], w[1], w[2], strerror (ERANGE));
  semctl (id, 0, IPC_RMID);
  stop_server ();
}
