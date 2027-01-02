/* sem_timedwait() with a time that has passed, or an invalid one, must
   return -1 and set errno. */
#include <stdio.h>
#include <errno.h>
#include <semaphore.h>
#include <string.h>
#include <time.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  sem_t sem;
  sem_init (&sem, 0, 0);
  struct timespec past, bad;
  clock_gettime (CLOCK_REALTIME, &past);
  bad = past;
  past.tv_sec -= 1;
  bad.tv_sec += 1;
  bad.tv_nsec = -1;

  errno = 0;
  int r = sem_timedwait (&sem, &past), e = errno;
  printf ("%s: time has passed: sem_timedwait() returned %d, errno %d (%s); expected -1, errno ETIMEDOUT (%d)\n",
	  r == -1 && e == ETIMEDOUT ? "ok" : "BUG", r, e, strerror (e), ETIMEDOUT);
  errno = 0;
  r = sem_timedwait (&sem, &bad), e = errno;
  printf ("%s: tv_nsec -1: sem_timedwait() returned %d, errno %d (%s); expected -1, errno EINVAL (%d)\n",
	  r == -1 && e == EINVAL ? "ok" : "BUG", r, e, strerror (e), EINVAL);
  return 0;
}
