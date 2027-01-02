/* A normal user may not raise msg_qbytes, and must get EPERM then. */
#include "server.h"
int
main (void)
{
  start_server ();
  int id = msgget (IPC_PRIVATE, 0600);
  struct msqid_ds ds;
  msgctl (id, IPC_STAT, &ds);
  printf ("uid %d, msg_qbytes %ld\n", (int) getuid (), (long) ds.msg_qbytes);
#ifdef __CYGWIN__
  ds.msg_qbytes = 1000;
  if (msgctl (id, IPC_SET, &ds)) perror ("IPC_SET, less");
#endif
  ds.msg_qbytes = 1000000000;
  errno = 0;
  int r = msgctl (id, IPC_SET, &ds);
  printf ("%s: msgctl (IPC_SET) with a larger msg_qbytes, as a normal user: %d, errno %d (%s), expected -1, %d (%s)\n",
	  r == -1 && errno == EPERM ? "ok" : "BUG", r, errno, strerror (errno), EPERM, strerror (EPERM));
  msgctl (id, IPC_RMID, NULL);
  stop_server ();
}
