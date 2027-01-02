/* A thread with a stack of 4 GB or more */
#include <stdio.h>
#include <string.h>
#include <pthread.h>

static void *
fn (void *arg)
{
  pthread_attr_t a;
  void *addr;
  size_t size = 0;
  pthread_getattr_np (pthread_self (), &a);
  pthread_attr_getstack (&a, &addr, &size);
  *(size_t *) arg = size;
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int i = 0; i < 2; i++)
    {
      pthread_attr_t a;
      pthread_t t;
      size_t want = 0x100000000UL + (i ? 0x10000 : 0), size = 0;
      pthread_attr_init (&a);
      int r = pthread_attr_setstacksize (&a, want);
      int c = pthread_create (&t, &a, fn, &size);
      if (!c)
	pthread_join (t, NULL);
      printf ("%s: pthread_attr_setstacksize (%#zx) returned %d, pthread_create() %d (%s), the stack has %#zx bytes\n",
	      r || c || size >= want ? "ok" : "BUG", want, r, c, strerror (c), size);
    }
  return 0;
}
