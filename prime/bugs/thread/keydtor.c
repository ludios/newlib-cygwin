/* A destructor that sets the value of another key, whose own destructor was
   already considered, must make pthread_exit() go through the keys again. */
#include <stdio.h>
#include <pthread.h>

static pthread_key_t first, second;
static int first_calls;

static void first_dtor (void *p) { first_calls++; }
static void second_dtor (void *p) { pthread_setspecific (first, (void *) 1); }

static void *
fn (void *arg)
{
  pthread_setspecific (second, (void *) 1);
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_key_create (&first, first_dtor);
  pthread_key_create (&second, second_dtor);
  pthread_t t;
  pthread_create (&t, NULL, fn, NULL);
  pthread_join (t, NULL);
  printf ("%s: the first key's destructor was called %d times, expected 1\n",
	  first_calls == 1 ? "ok" : "BUG", first_calls);
  return 0;
}
