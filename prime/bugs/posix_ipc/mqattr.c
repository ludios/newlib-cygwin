/* After mq_open () failed with EFAULT, other threads must still be able to
   open files. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <mqueue.h>
#include <pthread.h>
#include <unistd.h>

static volatile int opened;
static void *
fn (void *arg)
{
  opened = open ("/dev/null", O_RDONLY) >= 0;
  return NULL;
}

int
main (void)
{
  pthread_t t;
  setvbuf (stdout, NULL, _IONBF, 0);
  mq_unlink ("/wb-mqattr");
  mqd_t m = mq_open ("/wb-mqattr", O_CREAT | O_RDWR, 0600, (struct mq_attr *) 16);
  printf ("  mq_open() with an invalid attr returned %d (%s)\n", (int) m, strerror (errno));
  pthread_create (&t, NULL, fn, NULL);
  for (int i = 0; i < 50 && !opened; i++)
    usleep (100000);
  printf ("%s: after that, open() in another thread %s, expected it to succeed\n",
	  opened ? "ok" : "BUG", opened ? "succeeded" : "still waits after 5 s");
  mq_unlink ("/wb-mqattr");
  _exit (0);
}
