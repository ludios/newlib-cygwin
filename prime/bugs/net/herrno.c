/* All threads share one h_errno, though gethostbyname () etc. keep their results per
   thread. So a thread can't rely on it if another one looks up a name. */
#include <stdio.h>
#include <netdb.h>
#include <pthread.h>
#include <sys/socket.h>
static void *other (void *arg)
{
  gethostbyname2 ("127.0.0.1", AF_INET);
  return NULL;
}
int main ()
{
  pthread_t t;
  setvbuf (stdout, NULL, _IONBF, 0);
  struct hostent *h = gethostbyname ("nosuchhost.invalid");
  int before = h_errno;
  pthread_create (&t, NULL, other, NULL);
  pthread_join (t, NULL);
  printf ("%s: gethostbyname returned %s, h_errno %d, and after gethostbyname2 in another thread %d, expected %d\n",
	  h_errno == before ? "ok" : "BUG", h ? "an address" : "NULL", before, h_errno, before);
  return 0;
}
