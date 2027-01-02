/* A joinable thread must not say that it is detached while another thread waits
   in pthread_join() for it. */
#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

static void *
fn (void *arg)
{
  pthread_attr_t a;
  int state = -1;
  sleep (1);
  pthread_getattr_np (pthread_self (), &a);
  pthread_attr_getdetachstate (&a, &state);
  printf ("%s: pthread_attr_getdetachstate() says %s, expected PTHREAD_CREATE_JOINABLE\n",
	  state == PTHREAD_CREATE_JOINABLE ? "ok" : "BUG",
	  state == PTHREAD_CREATE_JOINABLE ? "PTHREAD_CREATE_JOINABLE" : "PTHREAD_CREATE_DETACHED");
  return NULL;
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t;
  pthread_create (&t, NULL, fn, NULL);
  pthread_join (t, NULL);
  return 0;
}
