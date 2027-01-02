/* regtool set, add, unset and remove ask for KEY_ALL_ACCESS, so they fail if the
   user may write to a key, but not change its owner or permissions. */
#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <sddl.h>
#define KEY "Software\\winsup-bugs\\utils-regtool\\acl"
int main (void)
{
  HKEY k;
  SECURITY_ATTRIBUTES sa = { sizeof sa };
  setvbuf (stdout, NULL, _IONBF, 0);
  /* Everyone: KEY_READ | KEY_WRITE | DELETE; SYSTEM: all */
  ConvertStringSecurityDescriptorToSecurityDescriptorA ("D:P(A;CI;0x3001f;;;WD)(A;CI;KA;;;SY)", 1, &sa.lpSecurityDescriptor, 0);
  RegDeleteTreeA (HKEY_CURRENT_USER, KEY);
  RegDeleteKeyA (HKEY_CURRENT_USER, KEY);
  printf ("create: %ld\n", RegCreateKeyExA (HKEY_CURRENT_USER, KEY, 0, 0, 0, KEY_READ, &sa, &k, 0));
  int w = system ("/cygdrive/c/Windows/System32/reg.exe add 'HKCU\\" KEY "' /v a /d 1 /f");
  int r = system ("regtool -s set '\\HKCU\\" KEY "\\b' 1");
  printf ("%s: regtool set: exit status %d, expected 0; reg.exe add: %d\n", r ? "BUG" : "ok", r >> 8, w >> 8);
}
