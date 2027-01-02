/* mtx_init() never destroys its pthread_mutexattr_t, so each call leaks. */
#include <stdio.h>
#include <threads.h>
#include <malloc.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  enum { N = 1000000 };
  mtx_t m;
  for (int i = 0; i < 1000; i++)
    {
      mtx_init (&m, mtx_plain);
      mtx_destroy (&m);
    }
  size_t before = mallinfo ().uordblks;
  for (int i = 0; i < N; i++)
    {
      if (mtx_init (&m, mtx_plain) != thrd_success)
	{
	  printf ("mtx_init failed at %d\n", i);
	  return 1;
	}
      mtx_destroy (&m);
    }
  size_t leaked = mallinfo ().uordblks - before;
  printf ("%s: %d times mtx_init() and mtx_destroy() leave %zu bytes allocated, expected 0\n",
	  leaked > N ? "BUG" : "ok", N, leaked);
}
