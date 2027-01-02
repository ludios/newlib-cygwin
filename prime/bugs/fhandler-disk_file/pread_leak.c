/* Two threads call the first pread() of a descriptor at the same time: one of
   two handles is never closed, so that the directory can't be renamed. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <pthread.h>
#include <sys/stat.h>
static int fd;
static pthread_barrier_t barrier;
static void *
reader (void *arg)
{
  char c;
  pthread_barrier_wait (&barrier);
  pread (fd, &c, 1, 0);
  return NULL;
}
int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  rmdir ("dir2");
  mkdir ("dir", 0700);
  pthread_barrier_init (&barrier, NULL, 2);
  int i, res = 0, err = 0;
  for (i = 1; i <= 500 && !res; i++)
    {
      pthread_t t[2];
      fd = open ("dir/file", O_CREAT | O_RDWR, 0600);
      write (fd, "x", 1);
      for (int k = 0; k < 2; k++)
	pthread_create (&t[k], NULL, reader, NULL);
      for (int k = 0; k < 2; k++)
	pthread_join (t[k], NULL);
      close (fd);
      if ((res = rename ("dir", "dir2")) == 0)
	rename ("dir2", "dir");
      else
	err = errno;
    }
  unlink ("dir/file");
  rmdir ("dir");
  if (res)
    printf ("BUG: after close() in round %d, rename() of the directory fails (%s), because a handle of the file is still open; expected 0\n",
	    i - 1, strerror (err));
  else
    printf ("ok: rename() succeeded 500 times\n");
  return 0;
}
