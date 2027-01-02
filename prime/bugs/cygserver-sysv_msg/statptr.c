/* msgctl (IPC_STAT) with an invalid pointer */
#include "server.h"
int
main (void)
{
  start_server ();
  int id = msgget (IPC_PRIVATE, 0600);
  struct msqid_ds *volatile nowhere = NULL;
  errno = 0;
  int r = msgctl (id, IPC_STAT, nowhere);
  printf ("%s: msgctl (IPC_STAT) with a NULL pointer returned %d, errno %d, expected -1, %d (%s)\n",
	  r == -1 && errno == EFAULT ? "ok" : "BUG", r, errno, EFAULT, strerror (EFAULT));
  msgctl (id, IPC_RMID, NULL);
  stop_server ();
}
