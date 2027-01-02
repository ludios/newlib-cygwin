/* Many aio_read()s of a file in text mode.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#ifndef O_TEXT
#define O_TEXT 0
#endif
#define N 32
#define SIZE 1000
#define ROUNDS 100
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static struct aiocb cb[N];
  static char buf[N][SIZE];
  int fd = open ("text.tmp", O_RDWR | O_CREAT | O_TRUNC, 0600);
  for (int i = 0; i < N; i++)
    {
      memset (buf[i], 'A' + i, SIZE);
      write (fd, buf[i], SIZE);
    }
  close (fd);
  fd = open ("text.tmp", O_RDONLY | O_TEXT);
  int wrong = 0, len = 0, pos = 0;
  for (int r = 0; r < ROUNDS; r++)
    {
      memset (buf, 0, sizeof buf);
      for (int i = 0; i < N; i++)
	{
	  cb[i] = (struct aiocb) { .aio_fildes = fd, .aio_buf = buf[i], .aio_nbytes = SIZE, .aio_offset = i * SIZE,
				   .aio_sigevent.sigev_notify = SIGEV_NONE };
	  while (aio_read (&cb[i])) if (errno != EAGAIN) { perror ("aio_read"); return 1; }
	}
      for (int i = 0; i < N; i++)
	{
	  while (aio_error (&cb[i]) == EINPROGRESS) usleep (1);
	  ssize_t n = aio_return (&cb[i]);
	  if (n != SIZE) { if (!len++) printf ("AIO %d: %zd bytes\n", i, n); }
	  else if (buf[i][0] != 'A' + i || buf[i][SIZE - 1] != 'A' + i)
	    if (!wrong++) printf ("AIO %d for offset %d got the data of offset %d\n", i, i * SIZE, (buf[i][0] - 'A') * SIZE);
	}
      if (lseek (fd, 0, SEEK_CUR) != 0) pos++, lseek (fd, 0, SEEK_SET);
      usleep (20000);
    }
  printf ("%s: of %d reads, %d got the data of another offset, %d a wrong length; the file position changed in %d of %d rounds; expected 0\n",
	  wrong || len || pos ? "BUG" : "ok", N * ROUNDS, wrong, len, pos, ROUNDS);
  unlink ("text.tmp");
}
