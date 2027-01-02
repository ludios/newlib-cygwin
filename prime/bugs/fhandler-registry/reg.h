/* Helpers: a scratch key below HKCU\Software\winsup-bugs\fhandler-registry. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <wchar.h>
#include <sys/stat.h>
#include <sys/wait.h>
#define BASEW L"Software\\winsup-bugs\\fhandler-registry"
#define BASE "/proc/registry/HKEY_CURRENT_USER/Software/winsup-bugs/fhandler-registry"
static HKEY
make_key (const wchar_t *sub)
{
  wchar_t p[1024]; HKEY k;
  swprintf (p, 1024, L"%ls\\%ls", BASEW, sub);
  RegDeleteTreeW (HKEY_CURRENT_USER, p);
  LONG e = RegCreateKeyExW (HKEY_CURRENT_USER, p, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL);
  if (e) { printf ("RegCreateKeyEx: %ld\n", e); exit (2); }
  return k;
}
static void
drop_key (const wchar_t *sub)
{
  wchar_t p[1024];
  swprintf (p, 1024, L"%ls\\%ls", BASEW, sub);
  RegDeleteTreeW (HKEY_CURRENT_USER, p);
}
static void
sub_key (HKEY k, const wchar_t *name)
{
  HKEY s;
  LONG e = RegCreateKeyExW (k, name, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &s, NULL);
  if (e) { printf ("RegCreateKeyEx(%ls): %ld\n", name, e); exit (2); }
  RegCloseKey (s);
}
static void
set_value (HKEY k, const wchar_t *name, DWORD type, const void *data, DWORD size)
{
  LONG e = RegSetValueExW (k, name, 0, type, data, size);
  if (e) { printf ("RegSetValueEx: %ld\n", e); exit (2); }
}
