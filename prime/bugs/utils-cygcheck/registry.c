/* cygcheck -s -r: names and values of registry entries. Takes about 40 s. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

int
main (void)
{
  static const char key[] = "Software\\winsup-bugs\\utils-cygcheck";
  char line[1000];
  int found = 0;
  HKEY k;

  setvbuf (stdout, NULL, _IONBF, 0);
  LONG r = RegCreateKeyExA (HKEY_CURRENT_USER, "Software\\winsup-bugs\\utils-cygcheck\\Cygwin", 0, 0, 0, KEY_ALL_ACCESS, 0, &k, 0);
  r = r ?: RegSetValueExA (k, "first", 0, REG_SZ, (BYTE *) "C:\\cygwin64", 12);
  r = r ?: RegSetValueExA (k, "empty", 0, REG_SZ, (BYTE *) "", 0);
  if (r)
    return printf ("registry: %ld\n", r);
  FILE *f = popen ("cygcheck -s -r -d 2>/dev/null", "r");
  while (fgets (line, sizeof line, f))
    {
      line[strcspn (line, "\r\n")] = 0;
      if (found && found < 3)
	{
	  const char *expected = found == 1 ? "  first = 'C:\\cygwin64'" : "  empty = ''";
	  printf ("%s: cygcheck -s -r prints \"%s\", expected \"%s\"\n",
		  strcmp (line, expected) ? "BUG" : "ok", line, expected);
	  found++;
	}
      if (strstr (line, "winsup-bugs\\utils-cygcheck\\Cygwin"))
	found = 1;
    }
  pclose (f);
  RegDeleteTreeA (HKEY_CURRENT_USER, key);
  if (!found)
    printf ("cygcheck didn't get to the key\n");
  return 0;
}
