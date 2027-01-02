/* fork() fails as long as a descriptor of a FIFO is open that was opened with O_PATH,
   and a program that gets such a descriptor from exec() dies at its start */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <process.h>
int main (int c, char **v)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (c > 1) return 7;
  unlink ("fifopath.fifo");
  mkfifo ("fifopath.fifo", 0600);
  int fd = open ("fifopath.fifo", O_PATH);
  printf ("open: %d\n", fd);
  errno = 0;
  pid_t p = fork ();
  if (!p) _exit (0);
  int e = errno, st = -1;
  if (p > 0) waitpid (p, &st, 0);
  printf ("%s: fork() with an O_PATH descriptor of a FIFO returns %d (%s), status %x, expected a process id and 0\n", p < 0 || st ? "BUG" : "ok", p, strerror (e), st);
  /* A process that starts the program without fork() first */
  char *args[] = { v[0], "child", NULL };
  st = -1;
  p = spawnv (_P_NOWAIT, v[0], (const char **) args);
  if (p > 0) waitpid (p, &st, 0);
  printf ("%s: a program that gets the descriptor ends with status %x, expected 700\n", st == 0x700 ? "ok" : "BUG", st);
  close (fd);
  unlink ("fifopath.fifo");
  return 0;
}
