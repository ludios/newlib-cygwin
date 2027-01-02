/* regtool get prints what is behind a string that is stored without a NUL. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
int main (void)
{
  HKEY k;
  setvbuf (stdout, NULL, _IONBF, 0);
  RegCreateKeyExA (HKEY_CURRENT_USER, "Software\\winsup-bugs\\utils-regtool\\unterm", 0, 0, 0, KEY_ALL_ACCESS, 0, &k, 0);
  setenv ("LC_ALL", "en_US.UTF-8", 1);
  for (int len = 0; len <= 8; len += 2)
    {
      char out[1000], want[20] = "";
      RegSetValueExW (k, L"v", 0, REG_SZ, (BYTE *) L"abcdefgh", len * 2);
      FILE *f = popen ("regtool get /HKCU/Software/winsup-bugs/utils-regtool/unterm/v", "r");
      size_t n = fread (out, 1, sizeof out - 1, f);
      out[n] = 0;
      pclose (f);
      strncat (want, "abcdefgh", len);
      strcat (want, "\n");
      printf ("%s: REG_SZ of %d bytes without NUL: got %zu bytes:", strcmp (out, want) ? "BUG" : "ok", len * 2, n);
      for (size_t i = 0; i < n; i++) printf (" %02x", out[i] & 255);
      printf (", expected %zu bytes\n", strlen (want));
    }
  system ("for p in Psched/0 Psched/1 RFCOMM/0 RFCOMM/1 Tcpip/0 Tcpip6/0 afunix/0; do printf '%s: ' $p; regtool get /HKLM/SYSTEM/ControlSet001/Services/${p%/*}/Parameters/Winsock/${p#*/}/szProtocol | od -An -c | tail -n 2 | tr -d '\\n'; echo; done");
}
