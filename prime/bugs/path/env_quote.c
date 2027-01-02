/* A Windows PATH with an unpaired quote, or with a semicolon between quotes */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <windows.h>
int main (int argc, char **argv)
{
  static const struct { const char *in, *bad; } v[] = {
    { "C:\\Windows;\"C:\\Program Files\";C:\\b", "/cygdrive/c/Program File:" },	/* correct */
    { "C:\\Windows;\";C:\\b", "::" },			/* an empty element means the working directory */
    { "C:\\Windows;\"C:\\Program Files;C:\\b", "/cygdrive/c/Program File:" },	/* last character lost */
    { "C:\\Windows;\"C:\\a;b\";C:\\b", "/cygdrive/c:" } };			/* C:\a;b is lost */
  char me[1000], cmd[1200], n[10];
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc == 1)
    {
      STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
      GetModuleFileNameA (NULL, me, 1000);
      for (int i = 0; i < sizeof v / sizeof *v; i++)
        {
	  sprintf (cmd, "\"%s\" %d", me, i); SetEnvironmentVariableA ("PATH", v[i].in);
	  sprintf (n, "%d", i);
	  char w[2000]; sprintf (w, "%s;C:\\b\\path\\bin", v[i].in); SetEnvironmentVariableA ("PATH", w);
	  CreateProcessA (me, cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi) || printf ("CreateProcess: %lu\n", GetLastError ());
	  WaitForSingleObject (pi.hProcess, 10000);
	}
      return 0;
    }
  const char *p = getenv ("PATH"), *in = v[atoi (argv[1])].in, *bad = v[atoi (argv[1])].bad;
  printf ("%s: PATH=%s gives %s%s%s\n", strstr (p, bad) ? "BUG" : "ok", in, p, strstr (p, bad) ? ", which shouldn't contain " : "", strstr (p, bad) ? bad : "");
  return 0;
}
