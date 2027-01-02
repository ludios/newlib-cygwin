/* A symlink below a directory that is opened as /proc/PID/fd/N must work. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>

#define DIR "/tmp/fd_symlink_directory"

int
main ()
{
  char p[100];
  struct stat st;
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("/tmp", 01777);
  mkdir (DIR, 0700);
  close (open (DIR "/file", O_CREAT | O_RDWR, 0600));
  symlink ("file", DIR "/link");
  int fd = open (DIR, O_RDONLY);
  sprintf (p, "/proc/self/fd/%d/file", fd);
  errno = 0;
  int r = stat (p, &st);
  printf ("stat (\"%s\") = %d, %s\n", p, r, strerror (errno));
  sprintf (p, "/proc/self/fd/%d/link", fd);
  errno = 0;
  r = stat (p, &st);
  printf ("%s: stat (\"%s\") = %d, %s, expected 0\n", r ? "BUG" : "ok", p, r, strerror (errno));
  unlink (DIR "/link");
  unlink (DIR "/file");
  rmdir (DIR);
}
