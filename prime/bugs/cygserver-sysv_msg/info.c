/* After all queues are gone, MSG_INFO (ipcs) must report no messages. */
#include "server.h"
struct m { long type; char text[100]; };
int
main (void)
{
  start_server ();
#ifndef __CYGWIN__
  struct msginfo i0, i1;
#define NUM(i) (i).msgmap
#define TOT(i) (i).msgtql
#else
  struct msg_info i0, i1;
#define NUM(i) (i).msg_num
#define TOT(i) (i).msg_tot
#endif
  struct m m = { 1 };
  msgctl (0, MSG_INFO, (struct msqid_ds *) &i0);
  for (int i = 0; i < 10; i++)
    {
      int id = msgget (IPC_PRIVATE, 0600);
      if (msgsnd (id, &m, 100, 0)) perror ("msgsnd");
      msgctl (id, IPC_RMID, NULL);
    }
  msgctl (0, MSG_INFO, (struct msqid_ds *) &i1);
  int num = NUM (i1) - NUM (i0), tot = TOT (i1) - TOT (i0);
  printf ("%s: 10 queues with a message of 100 bytes each were removed: MSG_INFO still counts %d messages with %d bytes, expected 0 and 0\n",
	  num || tot ? "BUG" : "ok", num, tot);
  msgctl (0, MSG_INFO, (struct msqid_ds *) &i0);
  int id = msgget (IPC_PRIVATE, 0600);
  msgsnd (id, &m, 100, 0);
  msgrcv (id, &m, 10, 0, MSG_NOERROR);
  msgctl (id, IPC_RMID, NULL);
  msgctl (0, MSG_INFO, (struct msqid_ds *) &i1);
  tot = TOT (i1) - TOT (i0);
  printf ("%s: after msgrcv() with MSG_NOERROR cut a message of 100 bytes to 10, MSG_INFO counts %d bytes, expected 0\n",
	  tot ? "BUG" : "ok", tot);
  stop_server ();
}
