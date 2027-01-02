/* A thread without a guard area */
#include <stdio.h>
#include <string.h>
#include <pthread.h>

static void *fn (void *arg) { return NULL; }

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_attr_t a;
  pthread_t t;
  pthread_attr_init (&a);
  int s = pthread_attr_setguardsize (&a, 0);
  int r = pthread_create (&t, &a, fn, NULL);
  if (!r)
    pthread_join (t, NULL);
  printf ("%s: pthread_attr_setguardsize (0) returned %d, and then pthread_create() %d (%s), expected 0 and 0\n",
	  s || r ? "BUG" : "ok", s, r, strerror (r));
  return 0;
}
