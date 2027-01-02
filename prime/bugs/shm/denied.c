/* shmat() of a segment that may not be read, while another one is attached: endless loop. */
#include "server.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server (NULL);
  int fd[2], id2, result[2] = { -1, 0 };
  pipe (fd);
  /* Another process makes a segment that nobody may read. */
  pid_t pid = fork ();
  if (pid == 0)
    {
      int id = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0);
      write (fd[1], &id, sizeof id);
      _exit (0);
    }
  read (fd[0], &id2, sizeof id2);
  waitpid (pid, NULL, 0);
  pid = fork ();
  if (pid == 0)
    {
      int id1 = shmget (IPC_PRIVATE, 65536, IPC_CREAT | 0600);
      void *p1 = shmat (id1, NULL, 0);
      printf ("first segment at %p\n", p1);
      errno = 0;
      void *p2 = shmat (id2, NULL, 0);
      result[0] = p2 == (void *) -1 ? -1 : 0;
      result[1] = errno;
      shmctl (id1, IPC_RMID, 0);
      write (fd[1], result, sizeof result);
      _exit (0);
    }
  int status = 0, i;
  for (i = 0; i < 100 && waitpid (pid, &status, WNOHANG) == 0; i++)
    usleep (100000);
  if (i == 100)
    {
      char cmd[100];
      kill (pid, SIGKILL);
      usleep (500000);
      int killed = waitpid (pid, NULL, WNOHANG) == pid;
      sprintf (cmd, "cat /proc/%d/stat | cut -d' ' -f14,15", pid);
      if (!killed) { printf ("SIGKILL doesn't end it, either; its user and system time in ms: "); system (cmd); }
      sprintf (cmd, "/bin/kill -f %d", pid); system (cmd);	/* TerminateProcess() */
      waitpid (pid, NULL, 0);
      printf ("BUG: shmat() of an unreadable segment still hasn't returned after 10 s; expected -1 with errno %d (EACCES) at once\n", EACCES);
    }
  else
    {
      read (fd[0], result, sizeof result);
      printf ("%s: shmat() of an unreadable segment = %d, errno %d; expected -1, %d\n", result[0] == -1 && result[1] == EACCES ? "ok" : "BUG", result[0], result[1], EACCES);
    }
  shmctl (id2, IPC_RMID, 0);
  stop_server ();
  return 0;
}
