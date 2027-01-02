/* read() in text mode reads one byte more if the last one is '\r', and keeps it
   for the next read(): without converting "\r\n", and only in this descriptor */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#ifndef O_TEXT
#define O_TEXT 0
#endif

static int
text_file (const char *data)
{
  int fd = open ("text_lookahead.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  write (fd, data, strlen (data));
  close (fd);
  return open ("text_lookahead.tmp", O_RDONLY | O_TEXT);
}

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  char a[10] = "", b[10] = "";

  int fd = text_file ("a\r\r\nb");
  long m = read (fd, a, sizeof a), n = 0, r;
  lseek (fd, 0, SEEK_SET);
  while ((r = read (fd, b + n, 2)) > 0)
    n += r;
  printf ("%s \"a\\r\\r\\nb\" has %ld bytes if read at once, %ld if read two by "
	  "two; expected the same\n", m == n ? "ok" : "BUG", m, n);

  fd = text_file ("ab\rcdef");
  read (fd, a, 3);
  memset (b, 0, sizeof b);
  read (dup (fd), b, 1);
  printf ("%s after read () of 3 bytes of \"ab\\rcdef\", a duplicate reads '%c'; "
	  "expected 'c'\n", *b == 'c' ? "ok" : "BUG", *b);

  fd = text_file ("ab\rcdef");
  read (fd, a, 3);
  if (!fork ())
    {
      read (fd, b, 1);
      _exit (*b);
    }
  int status;
  wait (&status);
  read (fd, b, 1);
  printf ("%s after that, a child reads '%c', and then the parent '%c'; "
	  "expected 'c' and 'd'\n",
	  WEXITSTATUS (status) == 'c' && *b == 'd' ? "ok" : "BUG",
	  WEXITSTATUS (status), *b);
  unlink ("text_lookahead.tmp");
  return 0;
}
