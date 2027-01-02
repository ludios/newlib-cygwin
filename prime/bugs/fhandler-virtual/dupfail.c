/* When dup() fails, it must not free the buffer of the original descriptor.  (That it
   fails for this file is a bug of registry.cc.) */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <windows.h>

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static char secret[16384];
  HKEY k;
  memset (secret, 'O', sizeof secret);
  RegCreateKeyExW (HKEY_CURRENT_USER, L"Software\\winsup-bugs\\fhandler-virtual", 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL);
  RegSetValueExW (k, L"other", 0, REG_BINARY, (BYTE *) secret, sizeof secret);
  RegCloseKey (k);

  int fd = open ("/proc/registry/HKEY_PERFORMANCE_DATA/2", O_RDONLY);
  if (fd < 0)
    {
      perror ("open");
      return 2;
    }
  char a[33] = "", b[33] = "";
  read (fd, a, 8);		/* "PERF" in UTF-16 */
  errno = 0;
  int fd2 = dup (fd);
  printf ("dup() returned %d (%s)\n", fd2, strerror (errno));
  int other = open ("/proc/registry/HKEY_CURRENT_USER/Software/winsup-bugs/fhandler-virtual/other", O_RDONLY);
  ssize_t n = read (fd, b, 32);
  int bad = n == 32 && !memcmp (b, secret, 32);
  printf ("%s: after that, read() from the original descriptor returned %s\n", bad ? "BUG" : "ok",
	  bad ? "the contents of another file, which was opened later" : "its own contents");
  return 0;
}
