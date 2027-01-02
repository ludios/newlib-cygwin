/* dlsym (RTLD_DEFAULT, ...) finds the functions of ntdll.dll before those of
   cygwin1.dll. ntdll's strtol() has a 32-bit long. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char *const names[] = { "strtol", "strtoul", "atol", "sprintf", "sscanf", "mbstowcs", "wcstombs", "exit", "time", "qsort", "longjmp" };
  for (size_t i = 0; i < sizeof names / sizeof *names; i++)
    {
      void *f = dlsym (RTLD_DEFAULT, names[i]);
      Dl_info d;
      if (f && dladdr (f, &d)) printf ("%s is from %s\n", names[i], d.dli_fname);
    }
  long (*f) (const char *, char **, int) = (long (*) (const char *, char **, int)) dlsym (RTLD_DEFAULT, "strtol");
  long is = f ("5000000000", NULL, 10), should = strtol ("5000000000", NULL, 10);
  printf ("%s: strtol (\"5000000000\") from dlsym (RTLD_DEFAULT) returned %ld, expected %ld\n", is == should ? "ok" : "BUG", is, should);
}
