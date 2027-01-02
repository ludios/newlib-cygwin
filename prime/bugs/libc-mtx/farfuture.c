/* mtx_timedlock() with a time in the far future gives up at once. */
#include <stdio.h>
#include <threads.h>
#include <time.h>
#include <stdint.h>

static mtx_t m;

static int
owner (void *arg)
{
  mtx_lock (&m);
  thrd_sleep (&(struct timespec) { 1, 0 }, NULL);
  mtx_unlock (&m);
  return 0;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  time_t secs[] = { INT32_MAX, UINT32_MAX, 900000000000, 1000000000000, INT64_MAX / 1000000000 * 1000, INT64_MAX / 2, INT64_MAX };
  mtx_init (&m, mtx_timed);
  for (int i = 0; i < sizeof secs / sizeof *secs; i++)
    {
      thrd_t t;
      thrd_create (&t, owner, NULL);
      thrd_sleep (&(struct timespec) { 0, 300000000 }, NULL);
      int r = mtx_timedlock (&m, &(struct timespec) { secs[i], 0 });
      printf ("%s: mtx_timedlock() until tv_sec %lld returned %d, expected thrd_success (%d); thrd_timedout is %d\n",
	      r == thrd_success ? "ok" : "BUG", (long long) secs[i], r, thrd_success, thrd_timedout);
      if (r == thrd_success)
	mtx_unlock (&m);
      thrd_join (t, NULL);
    }
}
