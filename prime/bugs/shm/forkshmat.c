/* shmget(), fork(), and shmat() in the child: crashes cygserver. */
#include "server.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server (NULL);
  int id = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0600);
  if (id == -1) { printf ("shmget: errno %d\n", errno); stop_server (); return 3; }
  int fd[2]; pipe (fd);
  pid_t pid = fork ();
  if (pid == 0)
    {
      errno = 0;
      char *p = shmat (id, NULL, 0);
      int e = p == (void *) -1 ? errno : 0;
      if (!e) strcpy (p, "x");
      write (fd[1], &e, sizeof e);
      _exit (0);
    }
  int e = -1;
  read (fd[0], &e, sizeof e);
  waitpid (pid, NULL, 0);
  sleep (1);
  int died = server_died ();
  errno = 0;
  struct shmid_ds ds;
  int r = shmctl (id, IPC_STAT, &ds);
  printf ("%s: child's shmat() %s (errno %d); cygserver %s (wait status 0x%x); parent's shmctl(IPC_STAT) = %d, errno %d, nattch %d; expected: success, still runs, 0, 0, 0\n",
	  e || died || r || ds.shm_nattch ? "BUG" : "ok", e ? "failed" : "worked", e, died ? "died" : "runs", died, r, r ? errno : 0, r ? -1 : (int) ds.shm_nattch);
  if (!r) shmctl (id, IPC_RMID, 0);
  stop_server ();
  return 0;
}
