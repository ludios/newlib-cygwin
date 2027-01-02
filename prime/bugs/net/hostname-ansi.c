/* gethostname () and uname () return a name with other letters than ASCII in the ANSI
   code page of Windows, instead of the charset of the program (UTF-8 by default). To show
   this without changing the name of the computer, the program replaces
   GetComputerNameExW (), on which GetComputerNameExA () is based, in its own process. */
#include <stdio.h>
#include <wchar.h>
#include <unistd.h>
#include <sys/utsname.h>
#include "hook.h"
static BOOL WINAPI fake (COMPUTER_NAME_FORMAT type, LPWSTR buf, LPDWORD size)
{
  static const WCHAR name[] = L"M\xdcLLER-PC";
  DWORD have = *size;
  *size = wcslen (name) + (have < wcslen (name) + 1);
  if (have < wcslen (name) + 1)
    {
      SetLastError (ERROR_MORE_DATA); return FALSE;
    }
  wcscpy (buf, name);
  return TRUE;
}
int main ()
{
  char name[100] = "", hex[300] = ""; struct utsname u;
  setvbuf (stdout, NULL, _IONBF, 0);
  hook ("kernelbase.dll", "GetComputerNameExW", fake);
  int r = gethostname (name, sizeof name);
  uname (&u);
  for (int i = 0; name[i]; i++)
    sprintf (hex + 3 * i, "%02x ", (unsigned char) name[i]);
  printf ("%s: gethostname () = %d, name: %s(%d chars), expected 4d c3 9c ... (M\xc3\x9cLLER-PC); code page %d; uname: %s\n",
	  !strcmp (name, "M\xc3\x9cLLER-PC") ? "ok" : "BUG", r, hex, (int) strlen (name), GetACP (), strcmp (u.nodename, name) ? "different" : "the same");
  return 0;
}
