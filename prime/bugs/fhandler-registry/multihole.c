/* A REG_MULTI_SZ value with an empty string in the middle is cut off there,
   e.g. PendingFileRenameOperations, where it means: delete the file. */
#include "reg.h"
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  HKEY k = make_key (L"multihole"); set_value (k, L"v", REG_MULTI_SZ, L"old1\0\0old2\0\0", 13 * 2); RegCloseKey (k);
  int fd = open (BASE "/multihole/v", O_RDONLY); char b[100]; ssize_t n = read (fd, b, sizeof b);
  printf ("%s: read() returned %zd bytes, \"", n < 12 ? "BUG" : "ok", n); for (int i = 0; i < n; i++) printf (b[i] ? "%c" : "\\0", b[i]);
  puts ("\", expected 13, \"old1\\0\\0old2\\0\\0\\0\""); drop_key (L"multihole"); return 0;
}
