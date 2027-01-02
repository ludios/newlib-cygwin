/* In the child handlers of pthread_atfork(), dlopen() doesn't run the DLL's
   constructors, and dlclose() leaves the unloaded DLL in Cygwin's list, so that
   the next fork() of the child crashes. */
#include "dlltest.h"

static void *zlib;
static int do_open;

static void handler (void)
{
  if (!do_open) { dlclose (zlib); return; }
  /* A constructor of this DLL initializes std::cout. */
  void *dll = dlopen ("/bin/cygstdc++-6.dll", RTLD_NOW);
  void **cout = dll ? dlsym (dll, "_ZSt4cout") : NULL;
  printf ("%s: dlopen() in an atfork handler: std::cout %s, expected initialized\n", cout && *cout ? "ok" : "BUG", !cout ? "not found" : *cout ? "initialized" : "uninitialized");
}

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  zlib = dlopen ("/bin/cygz.dll", RTLD_NOW);
  pthread_atfork (NULL, NULL, handler);
  for (; do_open < 2; ++do_open)
    {
      pid_t pid = fork ();
      if (pid == 0)
	{
	  if (do_open) _exit (0);
	  pid = _Fork ();
	  _exit (pid < 0);
	}
      int status;
      waitpid (pid, &status, 0);
      if (!do_open) printf ("%s: _Fork() after dlclose() in an atfork handler: wait status %#x, expected 0\n", status ? "BUG" : "ok", status);
    }
}
