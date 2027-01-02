/* If another process removes a segment, the process that called shmget() keeps its memory. */
#include "server.h"
#include "sections.h"
#define SIZE 0x1230000
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server (NULL);
  int gone = 0;
  for (int i = 0; i < 10; i++)
    {
      int id = shmget (IPC_PRIVATE, SIZE, IPC_CREAT | 0600);
      pid_t pid = fork ();
      if (pid == 0) _exit (shmctl (id, IPC_RMID, 0) ? 1 : 0);
      waitpid (pid, NULL, 0);
      struct shmid_ds ds;
      if (shmctl (id, IPC_STAT, &ds) == -1 && errno == EINVAL) gone++;
    }
  int n = sections (SIZE, NULL);
  printf ("%s: %d of 10 segments are removed, but this process still has %d handles to their sections, %d MB; expected 0\n", n ? "BUG" : "ok", gone, n, n * (SIZE >> 20));
  stop_server ();
  return 0;
}
