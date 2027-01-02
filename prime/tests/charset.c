/* charset.c: test strings that are invalid in their character set, or that
   another one can't represent

   Cygwin converts the names of files and users, and much else, between the
   program's character set and UTF-16.  What can't be converted becomes a Ctrl-X
   and UTF-8, or a character that is reserved for private use. */

#include "test.h"
#include <dirent.h>
#include <locale.h>
#include <pwd.h>
#include <syslog.h>

#ifdef __CYGWIN__
FIX (empty_registry_value, 10, "a string without data in /proc/registry")
{
  char name[40], path[100], data[200] = "";
  HKEY key;
  snprintf (name, sizeof name, "Software\\test-%d", getpid ());
  snprintf (path, sizeof path,
	    "/proc/registry/HKEY_CURRENT_USER/Software/test-%d/", getpid ());
  CHECK (RegCreateKeyExA (HKEY_CURRENT_USER, name, 0, NULL,
			  REG_OPTION_VOLATILE, KEY_ALL_ACCESS, NULL, &key, NULL)
	 == ERROR_SUCCESS);
  CHECK (RegSetValueExA (key, "empty", 0, REG_SZ, NULL, 0) == ERROR_SUCCESS);
  size_t end = strlen (path);
  bool good = true;
  for (int size = 1; size <= 64; size += 7)
    {
      char full[100];
      memset (full, 'S', sizeof full);
      CHECK (RegSetValueExA (key, "full", 0, REG_SZ, (BYTE *) full, size)
	     == ERROR_SUCCESS);
      /* This leaves the value in memory of that size. */
      strcpy (path + end, "full");
      int fd = open (path, O_RDONLY);
      good = good && read (fd, data, sizeof data) > 0;
      close (fd);
      strcpy (path + end, "empty");
      fd = open (path, O_RDONLY);
      data[0] = 'x';
      good = good && read (fd, data, sizeof data) == 1 && data[0] == 0;
      close (fd);
    }
  RegCloseKey (key);
  RegDeleteKeyA (HKEY_CURRENT_USER, name);
  CHECK (good);
}
#endif
