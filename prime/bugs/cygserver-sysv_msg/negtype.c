/* msgrcv() with a negative type must return the lowest type first. */
#include "server.h"
struct m { long type; char text[8]; };
int
main (void)
{
  start_server ();
  int id = msgget (IPC_PRIVATE, 0600);
  long types[] = { 3, 1, 2 }, got[3] = { 0 };
  struct m m = { 0, "x" };
  for (int i = 0; i < 3; i++)
    {
      m.type = types[i];
      if (msgsnd (id, &m, 1, 0)) perror ("msgsnd");
    }
  for (int i = 0; i < 3; i++)
    {
      if (msgrcv (id, &m, sizeof m.text, -5, IPC_NOWAIT) < 0) perror ("msgrcv");
      got[i] = m.type;
    }
  int bad = got[0] != 1 || got[1] != 2 || got[2] != 3;
  printf ("%s: sent the types 3 1 2, msgrcv (-5) returned %ld %ld %ld, expected 1 2 3\n",
	  bad ? "BUG" : "ok", got[0], got[1], got[2]);
  m.type = 1;
  msgsnd (id, &m, 1, 0);
  ssize_t n = msgrcv (id, &m, sizeof m.text, LONG_MIN, IPC_NOWAIT);
  printf ("%s: then sent the type 1, msgrcv (LONG_MIN) returned %zd, expected 1\n", n == 1 ? "ok" : "BUG", n);
  msgctl (id, IPC_RMID, NULL);
  stop_server ();
}
