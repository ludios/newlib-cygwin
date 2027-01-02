/* Characters U+F080 to U+F0FF in the data of a value are read as single invalid bytes. */
#include "reg.h"
#include <locale.h>
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0); setlocale (LC_ALL, "C.UTF-8");
  HKEY k = make_key (L"privuse"); set_value (k, L"v", REG_SZ, L"\xf0b7", 4); RegCloseKey (k);
  int fd = open (BASE "/privuse/v", O_RDONLY); unsigned char b[100]; ssize_t n = read (fd, b, sizeof b);
  printf ("%s: U+F0B7 reads as", n != 4 ? "BUG" : "ok"); for (int i = 0; i < n; i++) printf (" %02x", b[i]); puts (", expected ef 82 b7 00");
  drop_key (L"privuse"); return 0;
}
