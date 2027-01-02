/* If a value grows at the wrong moment, open() succeeds, but the file is empty. */
#include "reg.h"
static HKEY k; static char data[60000]; static volatile int stop;
static DWORD WINAPI writer (LPVOID a) { while (!stop) { RegSetValueExW (k, L"v", 0, REG_BINARY, data, 100); RegSetValueExW (k, L"v", 0, REG_BINARY, data, 60000); } return 0; }
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  k = make_key (L"growing"); set_value (k, L"v", REG_BINARY, data, 100);
  HANDLE t = CreateThread (NULL, 0, writer, NULL, 0, NULL);
  int empty = 0, n, fail = 0; static char b[70000];
  for (n = 0; n < 3000; n++) { int fd = open (BASE "/growing/v", O_RDONLY); if (fd < 0) { fail++; continue; } if (read (fd, b, sizeof b) == 0) empty++; close (fd); }
  stop = 1; WaitForSingleObject (t, 5000); drop_key (L"growing");
  printf ("%s: of %d times, open() failed %d times, and the value, which always has 100 or 60000 bytes, was empty %d times\n", empty ? "BUG" : "ok", n, fail, empty);
  return 0;
}
