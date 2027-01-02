/* Each lookup of a link below /dev/disk/by-*, and each opendir(), leaves the
   handles of all disks but the last one open. */
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <windows.h>

static DWORD
handles (void)
{
  DWORD n = 0;
  GetProcessHandleCount (GetCurrentProcess (), &n);
  return n;
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  struct stat st;
  int disks = 0;
  char dev[] = "/dev/sda";
  for (char c = 'a'; c <= 'z'; c++)
    {
      dev[7] = c;
      disks += !stat (dev, &st);
    }
  int leaked = 0;
  static const char *const dirs[] = { "/proc/self", "/dev/disk", "/dev/disk/by-drive", "/dev/disk/by-id",
      "/dev/disk/by-label", "/dev/disk/by-partuuid", "/dev/disk/by-uuid", "/dev/disk/by-voluuid" };
  for (int i = 0; i < 8; i++)
    {
      closedir (opendir (dirs[i]));
      DWORD before = handles ();
      for (int j = 0; j < 100; j++)
	closedir (opendir (dirs[i]));
      DWORD after = handles ();
      printf ("100 * opendir() + closedir() of %s: %ld more handles\n", dirs[i],
	      (long) (after - before));
      if (i)
	leaked += after - before;
    }
  stat ("/dev/disk/by-drive/c", &st);
  DWORD before = handles ();
  for (int j = 0; j < 100; j++)
    stat ("/dev/disk/by-drive/c", &st);
  DWORD after = handles ();
  printf ("100 * stat() of /dev/disk/by-drive/c: %ld more handles\n",
	  (long) (after - before));
  leaked += after - before;
  if (leaked > 50)
    printf ("BUG: %d handles leaked with %d disks, expected 0\n", leaked, disks);
  else
    printf ("ok (the bug needs at least 2 disks, this PC has %d)\n", disks);
  return 0;
}
