#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
/* A pipe opened through /proc/self/fd/N, then opened again through the new descriptor */
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2]; char n[40]; pipe (p);
  int fd = open ((sprintf (n, "/proc/self/fd/%d", p[1]), n), O_WRONLY);
  close (p[1]);
  errno = 0;
  int fd2 = open ((sprintf (n, "/proc/self/fd/%d", fd), n), O_WRONLY);
  printf ("%s second open() returned %d, %s; expected a descriptor\n", fd2 >= 0 ? "ok" : "BUG", fd2, strerror (errno));
}
