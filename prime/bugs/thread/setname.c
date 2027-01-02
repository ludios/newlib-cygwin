/* pthread_setname_np() leaks the name of each thread, and accepts a name that
   is too long for pthread_getname_np() */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <malloc.h>
#include <pthread.h>

static void *fn (void *arg) { pthread_setname_np (pthread_self (), "name"); return NULL; }

static void
threads (int n)
{
  pthread_t t;
  while (n--)
    {
      pthread_create (&t, NULL, fn, NULL);
      pthread_join (t, NULL);
    }
}

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  threads (100);
  int before = mallinfo ().uordblks;
  threads (1000);
  int leak = mallinfo ().uordblks - before;
  printf ("%s: 1000 threads with names, which were joined, left %d bytes allocated, expected 0\n",
	  leak > 1000 ? "BUG" : "ok", leak);
  char buf[16];
  int r = pthread_setname_np (pthread_self (), "0123456789abcdef");
  pthread_getname_np (pthread_self (), buf, sizeof buf);
  printf ("%s: pthread_setname_np() with 16 characters returned %d, then the name is \"%s\", expected ERANGE (%d)\n",
	  r == ERANGE ? "ok" : "BUG", r, buf, ERANGE);
  return 0;
}
