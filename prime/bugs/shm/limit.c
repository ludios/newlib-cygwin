/* If cygserver refuses a request (here, because it only handles 62 processes at
   once), fork() succeeds, but the child crashes when it uses the shared memory. */
#include "server.h"
#define N 70
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server (NULL);
  int id = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0600);
  volatile char *p = shmat (id, NULL, 0);
  p[0] = 'x';
  pid_t pid[N];
  int go[2]; pipe (go);
  int crashed = 0, worked = 0, refused = 0, n;
  for (n = 0; n < N; n++)
    {
      pid[n] = fork ();
      if (pid[n] == 0)
	{
	  char c;
	  close (go[1]);
	  c = p[0];		/* crashes */
	  p[1 + n] = 'y';
	  read (go[0], &c, 1);
	  _exit (0);
	}
      if (pid[n] < 0) { refused++; break; }
      for (int i = 0; i < 100 && p[1 + n] != 'y'; i++)
	{
	  int st;
	  if (waitpid (pid[n], &st, WNOHANG) == pid[n])
	    {
	      pid[n] = -1;
	      if (WIFSIGNALED (st)) { crashed++; if (crashed == 1) printf ("child %d died from signal %d\n", n + 1, WTERMSIG (st)); }
	      break;
	    }
	  usleep (20000);
	}
      if (p[1 + n] == 'y') worked++;
      if (crashed == 2) break;
    }
  printf ("%s: of %d children, %d could use the shared memory, %d crashed; expected 0 crashes (fork() failed %d times)\n", crashed ? "BUG" : "ok", n + 1 > N ? N : n + 1, worked, crashed, refused);
  close (go[0]); close (go[1]);
  while (waitpid (-1, NULL, WNOHANG) > 0);
  shmctl (id, IPC_RMID, 0);
  stop_server ();
  return 0;
}
