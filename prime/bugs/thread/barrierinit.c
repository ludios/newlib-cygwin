/* pthread_barrier_init() leaks the barrier if it fails */
#include <stdio.h>
#include <malloc.h>
#include <pthread.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_barrier_t b;
  int r = pthread_barrier_init (&b, NULL, 0), before = mallinfo ().uordblks;
  for (int i = 0; i < 1000; i++)
    pthread_barrier_init (&b, NULL, 0);
  int leak = mallinfo ().uordblks - before;
  printf ("%s: 1000 calls of pthread_barrier_init() that returned %d left %d bytes allocated, expected 0\n",
	  leak > 1000 ? "BUG" : "ok", r, leak);
  return 0;
}
