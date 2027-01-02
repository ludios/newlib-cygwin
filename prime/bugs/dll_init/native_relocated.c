/* Two Windows DLLs without ASLR prefer the same address, so that Windows
   relocates the second one. Then fork() nearly always fails. */
#include <windows.h>
#include "dlltest.h"

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  for (int n = 0; n < 2; ++n)
    {
      char name[50];
      sprintf (name, "./noaslr%d.dll", n);
      copy ("/cygdrive/c/Windows/System32/version.dll", name);
      int fd = open (name, O_RDWR);
      char header[1024];
      pread (fd, header, sizeof header, 0);
      IMAGE_NT_HEADERS *nt = (void *) (header + ((IMAGE_DOS_HEADER *) header)->e_lfanew);
      nt->OptionalHeader.DllCharacteristics &= ~(IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE | IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA);
      nt->OptionalHeader.CheckSum = 0;
      pwrite (fd, header, sizeof header, 0);
      close (fd);
      void *dll = dlopen (name, RTLD_NOW);
      printf ("%s: %p %s\n", name, dll, dll ? "" : dlerror ());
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
