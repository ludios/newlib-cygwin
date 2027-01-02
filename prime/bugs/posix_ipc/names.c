/* Names that shm_open () and sem_open () accept on Linux. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <unistd.h>

static void
test (const char *desc, const char *name, int sem)
{
  errno = 0;
  int failed = sem ? sem_open (name, O_CREAT, 0600, 1) == SEM_FAILED
		   : shm_open (name, O_CREAT | O_RDWR, 0600) < 0;
  printf ("%s: %s of %s %s%s, expected it to succeed\n", failed ? "BUG" : "ok",
	  sem ? "sem_open()" : "shm_open()", desc, failed ? "failed with " : "succeeded", failed ? strerror (errno) : "");
  if (sem)
    sem_unlink (name);
  else
    shm_unlink (name);
}

int
main (void)
{
  char name[300] = "";
  setvbuf (stdout, NULL, _IONBF, 0);
  test ("\"wb-names\", without a slash,", "wb-names", 1);
  test ("\"wb-names\", without a slash,", "wb-names", 0);
  name[0] = '/';
  memset (name + 1, 'x', 251);
  test ("a slash and 251 characters", name, 1);
  memset (name + 1, 'x', 255);
  test ("a slash and 255 characters", name, 0);
  return 0;
}
