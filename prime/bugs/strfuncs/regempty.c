/* A REG_SZ value without any data is read as one garbage byte, because
   _sys_wcstombs() doesn't write a '\0' if it converts no character. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <windows.h>
#define KEY "Software\\winsup-bugs\\strfuncs"
#define DIR "/proc/registry/HKEY_CURRENT_USER/Software/winsup-bugs/strfuncs/"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  HKEY k; LONG e = RegCreateKeyExA (HKEY_CURRENT_USER, KEY, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL);
  if (e) { printf ("RegCreateKeyEx: %d\n", e); return 2; }
  char v[101]; memset (v, 'S', 100); v[100] = 0;
    RegSetValueExA (k, "empty", 0, REG_SZ, NULL, 0);
  int bad = 0;
  for (int i = 1; i <= 64; i += 7)
    {
      char b[200]; int fd, n;
      RegSetValueExA (k, "full", 0, REG_SZ, v, i);
      int fds[8]; for (int j = 0; j < 8; j++) { fds[j] = open (DIR "full", O_RDONLY); read (fds[j], b, sizeof b); } for (int j = 0; j < 8; j++) close (fds[j]);
      fd = open (DIR "empty", O_RDONLY); b[0] = 0x55; n = read (fd, b, sizeof b); close (fd);
      int ok = n == 0 || (n == 1 && b[0] == 0); bad |= !ok;
      printf ("%s: read() returned %d, first byte %#x, expected 1, 0\n", ok ? "ok" : "BUG", n, (unsigned char) b[0]);
    }
  RegDeleteValueA (k, "full"); RegDeleteValueA (k, "empty"); RegCloseKey (k);
  RegDeleteKeyA (HKEY_CURRENT_USER, KEY);
  return bad;
}
