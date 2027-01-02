/* A Windows program that loads cygwin1.dll with LoadLibrary() and calls
   cygwin_dll_init(): signals don't work, and raise() never returns. */
#include "native.h"

static volatile int caught;

static void
handler (int sig)
{
  caught = sig;
}

static DWORD WINAPI
watchdog (void *arg)
{
  Sleep (5000);
  print ("BUG: raise (SIGUSR1) didn't return within 5 s, expected the handler to run\n");
  TerminateProcess (GetCurrentProcess (), 1);
  return 0;
}

static void
work (void)
{
  CreateThread (NULL, 0, watchdog, NULL, 0, NULL);
  load_cygwin ();
  GET (void *, signal, (int, void *));
  GET (int, raise, (int));
  signal (30, handler);		/* SIGUSR1 */
  int r = raise (30);
  print ("%s: raise (SIGUSR1) = %d, the handler got %d, expected 30\n",
	 caught == 30 ? "ok" : "BUG", r, caught);
}
