/* pwrite() in several threads to a file that was created without write
   permission */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#define THREADS 4
#define BLOCKS 200		/* for each thread */
static int fd;
static volatile int failed;
static void *
writer (void *arg)
{
  char buf[4096];
  memset (buf, 'A' + (long) arg, sizeof buf);
  for (long i = 0; i < BLOCKS; i++)
    if (pwrite (fd, buf, 4096, (i * THREADS + (long) arg) * 4096) != 4096)
      failed++;
  return NULL;
}
int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  unlink ("readonly");
  fd = open ("readonly", O_CREAT | O_EXCL | O_RDWR, 0444);
  pthread_t t[THREADS];
  for (long i = 0; i < THREADS; i++)
    pthread_create (&t[i], NULL, writer, (void *) i);
  for (int i = 0; i < THREADS; i++)
    pthread_join (t[i], NULL);
  int bad = 0;
  for (long i = 0; i < BLOCKS * THREADS; i++)
    {
      char buf[4096] = { 0 };
      if (pread (fd, buf, 4096, i * 4096) != 4096
	  || buf[0] != 'A' + i % THREADS || buf[4095] != 'A' + i % THREADS)
	bad++;
    }
  close (fd);
  unlink ("readonly");
  printf ("%s: %d of %d blocks are missing or wrong, and %d calls of pwrite() failed; expected none\n",
	  bad ? "BUG" : "ok", bad, BLOCKS * THREADS, failed);
  return 0;
}
