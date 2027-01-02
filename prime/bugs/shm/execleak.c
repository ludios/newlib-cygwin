/* Programs that are started with exec() inherit the handles of all segments. */
#include "server.h"
#include "sections.h"
#define SIZE 0x1230000
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1)
    {
      int n = sections (SIZE, NULL);
      printf ("%s: after execl(), the new program has %d handles to shared memory sections that it doesn't know; expected 0\n", n ? "BUG" : "ok", n);
      return 0;
    }
  start_server (NULL);
  int id[3];
  for (int i = 0; i < 3; i++)
    {
      id[i] = shmget (IPC_PRIVATE, SIZE, IPC_CREAT | 0600);
      shmat (id[i], NULL, 0);
    }
  pid_t pid = fork ();
  if (pid == 0) { execl ("/proc/self/exe", argv[0], "x", NULL); _exit (1); }
  waitpid (pid, NULL, 0);
  for (int i = 0; i < 3; i++) shmctl (id[i], IPC_RMID, 0);
  stop_server ();
  return 0;
}
