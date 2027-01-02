/* aio_read() at the end of a file gives 0.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void try (int fd, off_t off, const char *what, ssize_t want)
{
  static char buf[100];
  struct aiocb cb = { .aio_fildes = fd, .aio_buf = buf, .aio_nbytes = sizeof buf, .aio_offset = off };
  int res = aio_read (&cb), err = EINPROGRESS;
  for (int i = 0; i < 300 && (err = aio_error (&cb)) == EINPROGRESS; i++) usleep (10000);
  errno = 0;
  ssize_t n = aio_return (&cb);
  printf ("%s: %s: aio_read() = %d, aio_error() = %d (%s), aio_return() = %zd, expected 0 and %zd\n",
	  err || n != want ? "BUG" : "ok", what, res, err, strerror (err), n, want);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("eof.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  try (fd, 0, "empty file", 0);
  write (fd, "hello", 5);
  try (fd, 0, "offset 0 of 5", 5);
  try (fd, 5, "offset 5 of 5", 0);
  try (fd, 1000, "offset 1000 of 5", 0);
  try (fd, 5, "offset 5 of 5", 0);
  close (fd);
  fd = open ("eof.tmp", O_RDONLY);
  try (fd, 5, "new fd, offset 5 of 5", 0);
  unlink ("eof.tmp");
}
