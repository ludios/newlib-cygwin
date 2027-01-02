/* regtool -v list uses the type of a value as an index into types[] (12 entries). */
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <windows.h>
int main (void)
{
  HKEY k;
  setvbuf (stdout, NULL, _IONBF, 0);
  RegCreateKeyExA (HKEY_CURRENT_USER, "Software\\winsup-bugs\\utils-regtool\\type", 0, 0, 0, KEY_ALL_ACCESS, 0, &k, 0);
  RegSetValueExW (k, L"v", 0, 0x200000, (BYTE *) "x", 1);
  const char *cmd[] = { "regtool -v list /HKCU/Software/winsup-bugs/utils-regtool/type",
    /* exists on every Windows 11 */
    "regtool -v list '/HKLM/SYSTEM/ControlSet001/Control/Class/{4d36e96c-e325-11ce-bfc1-08002be10318}/Configuration/Reset/Driver' > /dev/null" };
  for (int i = 0; i < 2; i++)
    {
      int st = system (cmd[i]);
      printf ("%s: %s: %s %d, expected exit status 0\n", st ? "BUG" : "ok", cmd[i],
	      WIFSIGNALED (st) ? "killed by signal" : "exit status", WIFSIGNALED (st) ? WTERMSIG (st) : WEXITSTATUS (st));
    }
}
