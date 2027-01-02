/* getmntent() copies the folder that a volume is mounted in into 260 bytes.
   As a real mount point would disturb others, this program replaces
   GetVolumePathNamesForVolumeNameW() in its own memory by a version that adds
   such a folder, with a path of 255 characters, to the list of F:. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <wchar.h>
#include <mntent.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <windows.h>
static int pathlen = 255;
static WCHAR fill = L'x';
static BOOL WINAPI fake (LPCWSTR vol, LPWCH names, DWORD size, PDWORD ret)
{
  WCHAR fvol[64];
  GetVolumeNameForVolumeMountPointW (L"F:\\", fvol, 64);
  if (wcscmp (vol, fvol))
    return FALSE;
  /* "C:\xxx...\" 0 "F:\" 0 0 */
  wmemset (names, fill, pathlen + 1);
  memcpy (names, L"C:\\", 6);
  for (int i = 100; i < pathlen; i += 100) names[i] = L'\\';
  names[pathlen] = L'\\'; names[pathlen + 1] = 0;
  wcscpy (names + pathlen + 2, L"F:\\");
  names[pathlen + 6] = 0;
  *ret = pathlen + 7;
  return TRUE;
}
int main (int argc, char **argv)
{
  int status;
  setvbuf (stdout, NULL, _IONBF, 0);
  if (argc > 1) pathlen = atoi (argv[1]);
  if (argc > 2) fill = 0x4e2d;
  unsigned char *p = (void *) GetProcAddress (GetModuleHandleA ("kernel32"), "GetVolumePathNamesForVolumeNameW");
  DWORD old;
  VirtualProtect (p, 12, PAGE_EXECUTE_READWRITE, &old);
  p[0] = 0x48; p[1] = 0xb8; *(void **) (p + 2) = fake; p[10] = 0xff; p[11] = 0xe0;
  FILE *f = setmntent (MOUNTED, "r");
  struct mntent *m;
  while ((m = getmntent (f)))
    printf ("%s strlen dir %d fsname %d, %.30s %.30s %s %s, expected < 260\n",
            strlen (m->mnt_dir) >= 260 || strlen (m->mnt_fsname) >= 260 ? "BUG" : "ok",
            (int) strlen (m->mnt_dir), (int) strlen (m->mnt_fsname), m->mnt_fsname, m->mnt_dir, m->mnt_type, m->mnt_opts);
  endmntent (f);
  struct stat st;
  printf ("stat %d\n", stat ("/usr/bin/ls.exe", &st));
  return 0;
}
