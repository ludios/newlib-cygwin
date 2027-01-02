/* A REG_SZ value without any data reads as one byte of other memory of the DLL. */
#include "reg.h"
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  HKEY k = make_key (L"empty");
  set_value (k, L"other", REG_BINARY, "SECRETSECRETSEC", 16); set_value (k, L"empty", REG_SZ, "", 0); RegCloseKey (k);
  char b[20] = ""; int f[20];
  for (int i = 0; i < 20; i++) f[i] = open (BASE "/empty/other", O_RDONLY);
  for (int i = 0; i < 20; i++) close (f[i]);
  int fd = open (BASE "/empty/empty", O_RDONLY); ssize_t n = read (fd, b, sizeof b); close (fd);
  drop_key (L"empty");
  printf ("%s: an empty REG_SZ value reads as %zd byte(s): 0x%02x '%c', expected 0x00 or nothing\n", n > 0 && b[0] ? "BUG" : "ok", n, (unsigned char) b[0], b[0]);
  return 0;
}
