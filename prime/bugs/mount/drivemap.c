/* fixup_if_match() takes \Device\HarddiskVolume31 for \Device\HarddiskVolume3. */
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <sys/cygwin.h>
int main (void)
{
  wchar_t dev[300], path[400], vol[300];
  setvbuf (stdout, NULL, _IONBF, 0);
  QueryDosDeviceW (L"C:", dev, 300);
  void *map = (void *) cygwin_internal (CW_ALLOC_DRIVE_MAP);
  /* This is what NtQueryVirtualMemory() and GetProcessImageFileName() return. */
  swprintf (path, 400, L"%ls1\\dir\\prog.exe", dev);
  wcscpy (vol, path);
  wchar_t *r = (wchar_t *) cygwin_internal (CW_MAP_DRIVE_MAP, map, path);
  printf ("C: is %ls\n", dev);
  printf ("%s %ls -> %ls, expected no change\n", wcscmp (r, vol) ? "BUG" : "ok", vol, r);
  cygwin_internal (CW_FREE_DRIVE_MAP, map);
  return 0;
}
