/* aio_write() with O_APPEND appends, whatever aio_offset is.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int fd = open ("append.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  write (fd, "first,", 6);
  close (fd);
  fd = open ("append.tmp", O_RDWR | O_APPEND);
  unlink ("append.tmp");
  for (int i = 0; i < 2; i++)
    {
      struct aiocb cb = { .aio_fildes = fd, .aio_buf = i ? "third" : "second,", .aio_nbytes = i ? 5 : 7,
			  .aio_sigevent.sigev_notify = SIGEV_NONE };
      int res = aio_write (&cb);
      while (aio_error (&cb) == EINPROGRESS) usleep (1000);
      aio_return (&cb);
      usleep (100000);
    }
  char b[100] = "";
  pread (fd, b, 99, 0);
  printf ("%s: the file contains \"%s\", expected \"first,second,third\"\n",
	  strcmp (b, "first,second,third") ? "BUG" : "ok", b);
}
