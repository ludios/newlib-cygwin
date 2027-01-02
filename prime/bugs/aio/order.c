/* Several aio_write()s to a pipe must arrive in the order of the calls.  */
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define N 32
#define ROUNDS 100
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static struct aiocb cb[N];
  char in[N + 1] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdef", out[N + 1] = "", bad[N + 1] = "";
  int p[2], wrong = 0;
  pipe (p);
  for (int r = 0; r < ROUNDS; r++)
    {
      for (int i = 0; i < N; i++)
	{
	  cb[i] = (struct aiocb) { .aio_fildes = p[1], .aio_buf = &in[i], .aio_nbytes = 1,
				   .aio_sigevent.sigev_notify = SIGEV_NONE };
	  if (aio_write (&cb[i])) { perror ("aio_write"); return 1; }
	}
      for (int got = 0, n; got < N && (n = read (p[0], out + got, N - got)) > 0; got += n) ;
      if (strcmp (in, out)) wrong++, strcpy (bad, out);
      usleep (10000);
    }
  printf ("%s: %d of %d rounds had the wrong order, e.g.\n%s\nexpected\n%s\n", wrong ? "BUG" : "ok", wrong, ROUNDS, wrong ? bad : in, in);
}
