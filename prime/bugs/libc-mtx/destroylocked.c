/* C11 lets the owner of a mutex destroy it. */
#include <stdio.h>
#include <threads.h>
#include <malloc.h>
#ifdef __CYGWIN__
#include <windows.h>
#endif
int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int locked = 0; locked < 2; locked++)
    {
      unsigned long h0 = 0, h1 = 0;
#ifdef __CYGWIN__
      GetProcessHandleCount (GetCurrentProcess (), &h0);
#endif
      for (int i = 0; i < 10000; i++)
	{
	  mtx_t m;
	  mtx_init (&m, mtx_plain);
	  if (locked)
	    mtx_lock (&m);
	  mtx_destroy (&m);
	}
#ifdef __CYGWIN__
      GetProcessHandleCount (GetCurrentProcess (), &h1);
#endif
      printf ("%s: locked %d: %ld handles more, expected about 0\n", h1 - h0 > 1000 ? "BUG" : "ok", locked, h1 - h0);
    }
}
