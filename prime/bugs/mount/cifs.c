/* A share of Windows 11 isn't recognized as NTFS, but as "cifs", so file names
   that end in a dot get stored with another character. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <mntent.h>
#include <dirent.h>
#include <sys/mount.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <windows.h>
int main (void)
{
  struct mntent *m;
  char type[80] = "?";
  WCHAR name[300];
  char test[300], share[320];
  DWORD flags = 0;
  setvbuf (stdout, NULL, _IONBF, 0);
  GetVolumeInformationW (L"\\\\localhost\\c$\\", NULL, 0, NULL, NULL, &flags, name, 300);
  printf ("Windows says: %ls, flags %x\n", name, (int) flags);
  /* Not cygwin_conv_path(), because then Cygwin would know the disk as a local
     one: see remcache.c. */
  GetModuleFileNameA (NULL, test, sizeof test);
  *strrchr (test, '\\') = 0;
  sprintf (share, "//localhost/%c$%s", test[0], test + 2);
  mount (share, "/share", 0);
  FILE *f = setmntent (MOUNTED, "r");
  while ((m = getmntent (f)))
    if (!strcmp (m->mnt_dir, "/share"))
      strcpy (type, m->mnt_type);
  endmntent (f);
  printf ("%s type of the share is %s, expected ntfs\n", strcmp (type, "ntfs") ? "BUG" : "ok", type);
  close (open ("/share/dot.", O_CREAT | O_RDWR, 0644));
  WIN32_FIND_DATAW fd;
  swprintf (name, 300, L"%s\\dot*", test);
  HANDLE h = FindFirstFileW (name, &fd);
  printf ("%s file \"dot.\" is called \"", wcscmp (fd.cFileName, L"dot.") ? "BUG" : "ok");
  for (WCHAR *p = fd.cFileName; *p; p++)
    printf (*p < 128 ? "%c" : "<U+%04X>", *p);
  printf ("\" on the disk, expected \"dot.\"\n");
  FindClose (h);
  unlink ("/share/dot.");
  return 0;
}
