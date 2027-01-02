/* Each open() and lseek() of a registry file leaks memory of the DLL. */
#include "reg.h"
#include <psapi.h>
static long commit () { PROCESS_MEMORY_COUNTERS p; GetProcessMemoryInfo (GetCurrentProcess (), &p, sizeof p); return p.PagefileUsage / 1024; }
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  HKEY k = make_key (L"leak");
  static char data[60000]; set_value (k, L"big", REG_BINARY, data, sizeof data); RegCloseKey (k);
  for (int i = 0; i < 20; i++) close (open (BASE "/leak/big", O_RDONLY));
  long a = commit ();
  for (int i = 0; i < 1000; i++) close (open (BASE "/leak/big", O_RDONLY));
  long b = commit ();
  int fd = open (BASE "/leak/big", O_RDONLY);
  for (int i = 0; i < 1000; i++) lseek (fd, 0, SEEK_SET);
  close (fd);
  long c = commit ();
  drop_key (L"leak");
  printf ("%s: memory grew by %ld kB with 1000 x open() and close() of a value of 60000 bytes, by %ld kB with 1000 x lseek(), expected about 0\n", b - a > 1000 ? "BUG" : "ok", b - a, c - b);
  return 0;
}
