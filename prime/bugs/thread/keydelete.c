/* pthread_key_delete() must be callable from a key's destructor. */
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

static pthread_key_t key;
static volatile int done;

static void dtor (void *p) { pthread_key_delete (key); done = 1; }
static void *fn (void *arg) { pthread_setspecific (key, (void *) 1); return NULL; }

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_key_create (&key, dtor);
  pthread_t t;
  pthread_create (&t, NULL, fn, NULL);
  for (int i = 0; i < 50 && !done; i++)
    usleep (100000);
  printf ("%s: pthread_key_delete() in the destructor %s, expected it to return at once\n",
	  done ? "ok" : "BUG", done ? "returned" : "didn't return in 5 s");
  _exit (0);
}
