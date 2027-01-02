/* rename() copies a path of any length with a trailing slash into 32768 bytes. */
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
  p[39999] = '/'; p[40000] = 0;
  const char *what[] = { "rename", "mkdir", "rmdir" };
  for (int t = 0; t < 3; t++)
    {
      pid_t pid = fork ();
      if (!pid)
	{
	  struct stat st;
	  int r = t == 0 ? rename (p, "/tmp/x") : t == 1 ? mkdir (p, 0755) : rmdir (p), e = errno;
	  for (int i = 0; i < 20; i++) stat ("/tmp", &st);
	  _exit (r == -1 && e == ENAMETOOLONG ? 0 : 1);
	}
      int s; waitpid (pid, &s, 0);
      if (s) printf ("BUG: %s() of 40000 characters with a trailing slash: the process died or got a wrong errno, status 0x%x, expected ENAMETOOLONG\n", what[t], s);
      else printf ("ok: %s() of 40000 characters with a trailing slash fails with ENAMETOOLONG\n", what[t]);
    }
  return 0;
}
