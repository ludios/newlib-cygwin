/* Stop cygserver with SIGTERM, as "net stop cygserver" does, while programs send
   and receive messages. It must end normally. */
#include "server.h"
struct m { long type; char text[100]; };
enum { ROUNDS = 10 };
int
main (void)
{
  int status, panics = 0, hangs = 0;
  char out[300] = "";
  for (int round = 0; round < ROUNDS; round++)
    {
      strcpy (server_log, "x");
      start_server ();
      int id = msgget (IPC_PRIVATE, 0600);
      pid_t pid[4];
      for (int i = 0; i < 4; i++)
	if (!(pid[i] = fork ()))
	  {
	    struct m m = { 1 };
	    while (i & 1 ? !msgsnd (id, &m, 100, 0) : msgrcv (id, &m, 100, 0, 0) == 100);
	    _exit (0);
	  }
      usleep (300000);
      kill (server, SIGTERM);
      pid_t ended = 0;
      for (int k = 0; k < 100 && !(ended = waitpid (server, &status, WNOHANG)); k++)
	usleep (100000);
      if (!ended)
	{
	  hangs++;
	  if (getenv ("SHOW")) { char cmd[200]; sprintf (cmd, "tail -5 %s; ps -ef | grep %d", server_log, (int) server); system (cmd); }
	  stop_server ();
	}
      else if (status)
	{
	  panics++;
	  FILE *f = fopen (server_log, "r");
	  char line[300];
	  while (f && fgets (line, sizeof line, f))
	    if (strstr (line, "failed"))
	      strcpy (out, line);
	  if (f) fclose (f);
	}
      unlink (server_log);
      for (int i = 0; i < 4; i++)
	{ 
	  for (int k = 0; k < 50 && !waitpid (pid[i], NULL, WNOHANG); k++) usleep (100000);
	  kill (pid[i], SIGKILL);
	}
    }
  printf ("%s: cygserver, stopped with SIGTERM while 4 processes used a queue, ended with status 1 in %d of %d rounds, and did not end within 10 s in %d, expected 0. Its last words: %s\n",
	  panics || hangs ? "BUG" : "ok", panics, ROUNDS, hangs, out);
}
