/* The beginning of a root key's name is accepted instead of the whole name. */
#include "reg.h"
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct stat st; static const char *names[] = { "/proc/registry/HKEY_L/SOFTWARE", "/proc/registry/HKEY_C/Software", "/proc/registry/HKEY_LOCAL/SOFTWARE/Microsoft" };
  for (int i = 0; i < 3; i++) { errno = 0; int r = stat (names[i], &st); printf ("%s: stat(\"%s\") returned %d (%s), expected -1 (No such file or directory)\n", r ? "ok" : "BUG", names[i], r, strerror (errno)); }
  return 0;
}
