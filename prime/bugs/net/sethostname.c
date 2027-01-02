/* sethostname () silently cuts the name off after 15 characters. To show this without
   changing the name of the computer, the program replaces SetComputerNameExW () in its
   own process. (Don't run it as an administrator, just in case.) */
#include <stdio.h>
#include <unistd.h>
#include "hook.h"
static char got[100];
static BOOL WINAPI fake (COMPUTER_NAME_FORMAT type, LPCWSTR name)
{
  WideCharToMultiByte (CP_ACP, 0, name, -1, got, sizeof got, NULL, NULL);
  return TRUE;
}
int main ()
{
  const char name[] = "database-server-27";
  setvbuf (stdout, NULL, _IONBF, 0);
  hook ("kernel32.dll", "SetComputerNameExW", fake);
  int r = sethostname (name, strlen (name));
  printf ("%s: sethostname (\"%s\", %d) = %d, and gave Windows the name \"%s\", expected the whole name or an error\n",
	  r || !strcmp (got, name) ? "ok" : "BUG", name, (int) strlen (name), r, got);
  return 0;
}
