/* open() with O_RDWR succeeds, though nothing in the registry can be written. */
#include "reg.h"
int main ()
{
  setvbuf (stdout, NULL, _IONBF, 0);
  HKEY k = make_key (L"rdwr"); set_value (k, L"v", REG_SZ, L"x", 4); RegCloseKey (k);
  static const char *names[] = { "/proc/registry", "/proc/registry/HKEY_USERS", BASE "/rdwr", BASE "/rdwr/v" };
  for (int i = 0; i < 4; i++)
    {
      errno = 0; int a = open (names[i], O_WRONLY), ea = errno; errno = 0; int b = open (names[i], O_RDWR), eb = errno;
      printf ("%s: %s: O_WRONLY: %s; O_RDWR: %s, expected %s", b >= 0 ? "BUG" : "ok", names[i], a < 0 ? strerror (ea) : "success", b < 0 ? strerror (eb) : "success", i < 3 ? "EISDIR" : "EROFS or EACCES");
      if (b >= 0) { errno = 0; int r = write (b, "x", 1); printf ("; then write(): %s", r < 0 ? strerror (errno) : "success"); }
      puts ("");
    }
  drop_key (L"rdwr"); return 0;
}
