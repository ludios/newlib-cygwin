#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
/* FIONREAD on an empty pipe whose writing end is closed */
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int p[2], n = -5; pipe (p);
  int r = ioctl (p[0], FIONREAD, &n); printf ("empty: %d, n %d, %s\n", r, n, strerror (errno));
  write (p[1], "abc", 3);
  r = ioctl (p[0], FIONREAD, &n); printf ("3 bytes: %d, n %d, %s\n", r, n, strerror (errno));
  n = -5; errno = 0;
  r = ioctl (p[1], FIONREAD, &n); printf ("write end: %d, n %d, %s\n", r, n, strerror (errno));
  close (p[1]);
  r = ioctl (p[0], FIONREAD, &n); printf ("3 bytes, closed: %d, n %d, %s\n", r, n, strerror (errno));
  char b[3]; read (p[0], b, 3);
  n = -5; errno = 0;
  r = ioctl (p[0], FIONREAD, &n);
  printf ("%s ioctl (FIONREAD) at the end returned %d, %s, n = %d; expected 0, n = 0\n", r == 0 && n == 0 ? "ok" : "BUG", r, strerror (errno), n);
}
