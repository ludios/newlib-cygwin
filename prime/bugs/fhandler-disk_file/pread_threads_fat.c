/* pread() in several threads on a temporary file that was deleted after
   open(), on a FAT32 disk */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <pthread.h>
#define THREADS 4
#define BLOCKS 64
#define FILE_ "/cygdrive/f/fhandler-disk_file.del"
static int fd;
static volatile int bad, failed, calls;
static void *
reader (void *arg)
{
  char buf[4096];
  for (long i = 0; i < 1000; i++)
    {
      long block = (i * 7 + (long) arg * 13) % BLOCKS;
      __sync_fetch_and_add (&calls, 1);
      if (pread (fd, buf, 4096, block * 4096) != 4096)
	__sync_fetch_and_add (&failed, 1);
      else if (buf[0] != block || buf[4095] != block)
	__sync_fetch_and_add (&bad, 1);
    }
  return NULL;
}
int
main (void)
{
  char buf[4096];
  setvbuf (stdout, NULL, _IONBF, 0);
  fd = open (FILE_, O_CREAT | O_RDWR | O_TRUNC, 0600);
  for (int i = 0; i < BLOCKS; i++)
    {
      memset (buf, i, 4096);
      write (fd, buf, 4096);
    }
  unlink (FILE_);
  pthread_t t[THREADS];
  for (long i = 0; i < THREADS; i++)
    pthread_create (&t[i], NULL, reader, (void *) i);
  for (int i = 0; i < THREADS; i++)
    pthread_join (t[i], NULL);
  printf ("%s: %d of %d calls of pread() returned the data of another offset, and %d failed; expected none\n",
	  bad || failed ? "BUG" : "ok", bad, calls, failed);
  return 0;
}
