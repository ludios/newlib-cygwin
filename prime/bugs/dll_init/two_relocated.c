/* A copy of a loaded DLL can't get the address that it prefers. fork() copes with
   that if there is one such DLL, but with two of them, it always fails. */
#include "dlltest.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int n = 0; n < 3; ++n)
    {
      char name[50];
      sprintf (name, "./copy%d.dll", n);
      copy ("/bin/cygstdc++-6.dll", name);
      if (!dlopen (name, RTLD_NOW)) printf ("dlopen: %s\n", dlerror ());
      int failed = 0;
      for (int i = 0; i < 5; ++i)
	{
	  pid_t pid = fork ();
	  if (pid == 0) _exit (0);
	  if (pid < 0) ++failed; else wait (NULL);
	}
      printf ("%s: with %d relocated DLLs, %d of 5 fork()s failed, expected 0\n", failed ? "BUG" : "ok", n, failed);
    }
}
