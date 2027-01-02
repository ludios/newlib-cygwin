/* pthread_key_create() must fail with EAGAIN after PTHREAD_KEYS_MAX keys, or
   the keys after that must work as well. */
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <pthread.h>

#define MAX 2000
static int called[MAX];
static pthread_key_t keys[MAX];
static int n;

static void dtor (void *p) { called[(long) p - 1]++; }
static void *
fn (void *arg)
{
  for (long i = 0; i < n; i++)
    pthread_setspecific (keys[i], (void *) (i + 1));
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int r = 0, missing = 0;
  while (n < MAX && !(r = pthread_key_create (&keys[n], dtor)))
    n++;
  printf ("created %d keys, then: %s; PTHREAD_KEYS_MAX is %d\n", n, strerror (r), PTHREAD_KEYS_MAX);
  pthread_t t;
  pthread_create (&t, NULL, fn, NULL);
  pthread_join (t, NULL);
  for (int i = 0; i < n; i++)
    missing += !called[i];
  printf ("%s: the destructors of %d keys weren't called, expected 0\n", missing ? "BUG" : "ok", missing);

  pthread_key_delete (keys[--n]);
  called[0] = 0;
  pthread_create (&t, NULL, fn, NULL);
  pthread_join (t, NULL);
  printf ("%s: after deleting the last key, the destructor of the first key was called %d times, expected 1\n",
	  called[0] == 1 ? "ok" : "BUG", called[0]);
  return 0;
}
