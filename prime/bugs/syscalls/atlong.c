/* The *at() functions copy an absolute path of any length into 32768 bytes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/wait.h>
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char *p = malloc (40001);
  for (int i = 0; i < 40000; i++) p[i] = i % 100 ? 'a' : '/';
  p[40000] = 0;
  pid_t pid = fork ();
  if (!pid)
    {
      struct stat st;
      int r = fstatat (AT_FDCWD, p, &st, 0), e = errno;
      for (int i = 0; i < 20; i++) stat ("/tmp", &st);
      _exit (r == -1 && e == ENAMETOOLONG ? 0 : 1);
    }
  int s; waitpid (pid, &s, 0);
  if (s) printf ("BUG: fstatat() with an absolute path of 40000 characters: the process died or got a wrong errno, status 0x%x, expected ENAMETOOLONG\n", s);
  else puts ("ok: fstatat() with an absolute path of 40000 characters fails with ENAMETOOLONG");
  return 0;
}
