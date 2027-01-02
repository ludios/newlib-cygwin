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

/* An emoji needs two elements of UTF-16.  Put it where the buffer for a user's
   name only has room for one. */
FIX (emoji_at_end_of_buffer, 20, "a long user name with an emoji doesn't exist")
{
  bool set = setlocale (LC_ALL, "en_US.ISO-8859-1");
#ifdef __CYGWIN__
  CHECK (set);
#else
  (void) set;
#endif
  for (int i = 254; i < 259; i++)
    {
      static char name[20000];
      memset (name, 'A', sizeof name - 1);
      memcpy (name + i, "\x18\xf0\x9f\x98\x80", 5);
      CHECK (getpwnam (name) == NULL);
    }
}

/* The first three bytes of an emoji, and one that isn't valid anywhere */
FIX (cut_emoji, 10, "a file name with a part of an emoji")
{
  static const char name[] = "a\xf0\x9f\x98\xff" "b";
  struct stat st;
  CHECK (setlocale (LC_ALL, "C.UTF-8"));
  int fd = open (name, O_RDWR | O_CREAT | O_EXCL, 0644);
  CHECK (fd >= 0 && close (fd) == 0);
  CHECK (stat (name, &st) == 0);
  DIR *d = opendir (".");
  struct dirent *e;
  CHECK (d);
  while ((e = readdir (d)))
    {
      CHECK (e->d_name[0] == '.' || strcmp (e->d_name, name) == 0);
    }
  CHECK (unlink (name) == 0);
  openlog (name, 0, LOG_USER);
}

#ifdef __CYGWIN__
FIX (half_an_emoji, 10, "a Windows path that ends with half an emoji ends there")
{
  static const wchar_t path[] = L"C:\\foo\xd83d\0SECRET";
  char result[100];
  CHECK (setlocale (LC_ALL, "en_US.ISO-8859-1"));
  CHECK (cygwin_conv_path (CCP_WIN_W_TO_POSIX, path, result, sizeof result)
	 == 0);
  CHECK (strncmp (result, "/cygdrive/c/foo", 15) == 0);
  CHECK (!strstr (result, "SECRET"));
}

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
