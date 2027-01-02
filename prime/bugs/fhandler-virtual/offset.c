/* Descriptors made by dup() and fork() share the file offset.  */
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char b[10];
  int fd = open ("/proc/version", O_RDONLY), fd2 = dup (fd);
  read (fd2, b, 10);
  long long o = lseek (fd, 0, SEEK_CUR);
  printf ("%s: offset after read (dup (fd), 10 bytes): %lld, expected 10\n", o == 10 ? "ok" : "BUG", o);
  fd = open ("/proc/version", O_RDONLY);
  if (!fork ())
    {
      read (fd, b, 10);
      _exit (0);
    }
  wait (NULL);
  o = lseek (fd, 0, SEEK_CUR);
  printf ("%s: offset after a child has read 10 bytes: %lld, expected 10\n", o == 10 ? "ok" : "BUG", o);
  return 0;
}
