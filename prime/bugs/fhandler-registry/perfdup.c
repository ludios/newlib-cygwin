/* dup() of a file below HKEY_PERFORMANCE_DATA fails, and frees the buffer of the
   original, which then shows the data of other files. */
#include "reg.h"
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  HKEY k = make_key (L"perfdup"); static char other[16384]; memset (other, 'O', sizeof other);
  set_value (k, L"other", REG_BINARY, other, sizeof other); RegCloseKey (k);
  int fd = open ("/proc/registry/HKEY_PERFORMANCE_DATA/2", O_RDONLY);
  if (fd < 0) { perror ("open"); return 2; }
  char b[9] = "";
  errno = 0; int nfd = dup (fd), e = errno;
  int fd2 = open (BASE "/perfdup/other", O_RDONLY);
  read (fd, b, 8);
  drop_key (L"perfdup");
  printf ("%s: dup() returned %d (%s); then the first 8 bytes of the original are \"", nfd < 0 || memcmp (b, "P\0E\0R\0F\0", 8) ? "BUG" : "ok", nfd, nfd < 0 ? strerror (e) : "");
  for (int i = 0; i < 8; i++) printf (b[i] ? "%c" : "\\0", b[i]);
  puts ("\", expected \"P\\0E\\0R\\0F\\0\"");
  /* double free */
  close (fd); close (fd2);
  for (int i = 0; i < 20; i++)
    {
      int f1 = open ("/proc/registry/HKEY_PERFORMANCE_DATA/2", O_RDONLY), f2 = open ("/proc/registry/HKEY_PERFORMANCE_DATA/4", O_RDONLY);
      static char x[16384], y[16384]; int n = read (f1, x, sizeof x), m = read (f2, y, sizeof y);
      if (n == m && !memcmp (x + 0x70, y + 0x70, 1000)) { printf ("after close(), two files share a buffer\n"); break; }
      close (f1); close (f2);
    }
  return 0;
}
