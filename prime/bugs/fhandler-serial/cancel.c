/* A thread that is cancelled in read() or write() leaks an event. */
#include "ser.h"
#include <windows.h>
static void *reader (void *arg)
{
  char c;
  read (tty, &c, 1);
  return NULL;
}
static int handles (void)
{
  DWORD n = 0;
  GetProcessHandleCount (GetCurrentProcess (), &n);
  return n;
}
int main ()
{
  start ();
  int before = 0;
  for (int i = 0; i < 110; i++)
    {
      pthread_t th;
      if (i == 10)
	before = handles ();
      pthread_create (&th, NULL, reader, NULL);
      usleep (30000);
      pthread_cancel (th);
      pthread_join (th, NULL);
    }
  int n = handles () - before;
  printf ("%s: 100 threads cancelled in read(): %d more handles (expected: 0)\n", n >= 90 ? "BUG" : "ok", n);
  return 0;
}
