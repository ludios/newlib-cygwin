/* If a process has opened a named semaphore twice, sem_close() must not end
   both uses. */
#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <string.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  sem_unlink ("/winsup-bugs-semclose");
  sem_t *a = sem_open ("/winsup-bugs-semclose", O_CREAT, 0600, 0);
  sem_t *b = sem_open ("/winsup-bugs-semclose", 0);
  printf ("sem_open() returned %p and %p\n", a, b);
  if (a == SEM_FAILED || b == SEM_FAILED)
    return 1;
  sem_close (a);
  errno = 0;
  int value = -1;
  sem_post (b);
  int r = sem_getvalue (b, &value);
  printf ("%s: after one of two sem_close(), and sem_post(), sem_getvalue() returned %d (%s), value %d, expected 0, value 1\n",
	  r || value != 1 ? "BUG" : "ok", r, strerror (errno), value);
  sem_unlink ("/winsup-bugs-semclose");
  return 0;
}
