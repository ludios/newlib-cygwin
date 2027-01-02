/* read() in text mode when the last byte that it gets is '\r' */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#ifdef __CYGWIN__
#include <io.h>
#else
#define O_TEXT 0
#define setmode(fd, mode) 0
#endif

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char b[100];
  /* At the end of a file */
  int fd = open ("text_cr.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  write (fd, "abc\r", 4);
  close (fd);
  fd = open ("text_cr.tmp", O_RDONLY | O_TEXT);
  long n = read (fd, b, sizeof b);
  printf ("%s \"abc\\r\" at the end of a file: read () returned %ld bytes, "
	  "expected 4\n", n == 4 ? "ok" : "BUG", n);
  close (fd);
  unlink ("text_cr.tmp");
  /* If nothing follows yet */
  int p[2];
  pipe (p);
  fcntl (p[0], F_SETFL, O_NONBLOCK);
  setmode (p[0], O_TEXT);
  write (p[1], "a\r", 2);
  n = read (p[0], b, sizeof b);
  printf ("   \"a\\r\" in a nonblocking pipe: read () returned %ld\n", n);
  errno = 0;
  n = read (p[0], b, sizeof b);
  printf ("%s the next read () from the empty pipe: %ld, %s", n < 0 ? "ok" : "BUG",
	  n, strerror (errno));
  for (long i = 0; i < n; i++)
    printf (", byte %#x", (unsigned char) b[i]);
  printf ("; expected -1, %s\n", strerror (EAGAIN));
  return 0;
}
