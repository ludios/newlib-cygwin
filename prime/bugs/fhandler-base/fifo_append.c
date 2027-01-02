/* open (O_RDONLY | O_APPEND) of a FIFO that may only be read */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>

int
main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("fifo_append.tmp");
  mkfifo ("fifo_append.tmp", 0400);
  int fd = open ("fifo_append.tmp", O_RDONLY | O_NONBLOCK);
  printf ("   O_RDONLY: %s\n", fd < 0 ? strerror (errno) : "opened");
  errno = 0;
  fd = open ("fifo_append.tmp", O_RDONLY | O_NONBLOCK | O_APPEND);
  printf ("%s O_RDONLY | O_APPEND: %s; expected that it can be opened, too\n",
	  fd < 0 ? "BUG" : "ok", fd < 0 ? strerror (errno) : "opened");
  close (fd);
  /* The other way round: a FIFO that may only be written */
  chmod ("fifo_append.tmp", 0200);
  errno = 0;
  fd = open ("fifo_append.tmp", O_RDONLY | O_NONBLOCK | O_APPEND);
  printf ("%s O_RDONLY | O_APPEND with mode 0200: %s; expected %s\n",
	  fd < 0 && errno == EACCES ? "ok" : "BUG",
	  fd < 0 ? strerror (errno) : "opened", strerror (EACCES));
  if (fd >= 0)
    {
      char b[10] = "";
      int w = open ("fifo_append.tmp", O_WRONLY | O_NONBLOCK);
      write (w, "secret", 6);
      read (fd, b, 9);
      printf ("   it reads \"%s\" from the FIFO\n", b);
    }
  unlink ("fifo_append.tmp");
  return 0;
}
