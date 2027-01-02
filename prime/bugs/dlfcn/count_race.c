/* dlopen() and dlclose() in several threads lose counts, so a dlclose() fails. */
#include "lib.h"
#include <pthread.h>

static volatile int stop;
static long rounds, failed;
static void *thread (void *arg)
{
  while (!stop)
    {
      void *h = dlopen ("/usr/bin/" LIB, RTLD_LAZY);
      if (!h) { printf ("dlopen: %s\n", dlerror ()); continue; }
      if (dlclose (h)) __sync_fetch_and_add (&failed, 1);
      __sync_fetch_and_add (&rounds, 1);
    }
  return NULL;
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pthread_t t[12];
  for (int i = 0; i < 12; i++) pthread_create (&t[i], NULL, thread, NULL);
  for (int i = 0; i < 20 && !failed; i++) sleep (1);
  stop = 1;
  for (int i = 0; i < 12; i++) pthread_join (t[i], NULL);
  printf ("%s: %ld of %ld calls of dlclose() failed, expected 0\n", failed ? "BUG" : "ok", failed, rounds);
}
