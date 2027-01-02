/* Devices that readdir() lists below /proc/sys must exist for lstat().  */
#include "nt.h"

int
main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  int n = 0;
  char p[1000], example[300] = "";
  DIR *d = opendir ("/proc/sys/Device");
  struct dirent *e;
  while ((e = readdir (d)))
    {
      struct stat st;
      sprintf (p, "/proc/sys/Device/%s", e->d_name);
      if (lstat (p, &st) && errno == ENOENT)
	{
	  wchar_t w[500];
	  UNICODE_STRING u;
	  OBJECT_ATTRIBUTES a;
	  HANDLE h;
	  swprintf (w, 500, L"\\Device\\%s", e->d_name);
	  RtlInitUnicodeString (&u, w);
	  InitializeObjectAttributes (&a, &u, OBJ_CASE_INSENSITIVE, NULL, NULL);
	  /* STATUS_OBJECT_TYPE_MISMATCH: it exists, but isn't a directory */
	  if (NtOpenDirectoryObject (&h, 1, &a) == 0xC0000024 && !n++)
	    strcpy (example, e->d_name);
	}
    }
  printf ("%s: for %d devices in /proc/sys/Device, lstat() fails with ENOENT although they exist, e.g. \"%s\", expected 0\n", n ? "BUG" : "ok", n, example);
}
