/* A 100 MB NTFS disk in a file, without a drive letter, for quotas of its own.
   Needs ADMIN=1.  VHD_DEV is its /dev/sdX1, VHD_DIR its root directory.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/mount.h>
#include <sys/cygwin.h>
#include <sys/quota.h>
#include <windows.h>

static char vhd_dev[32], vhd_dir[100], vhd_file[300];

static void
diskpart (const char *commands)
{
  char script[] = "/tmp/diskpartXXXXXX", line[300];
  int fd = mkstemp (script);
  write (fd, commands, strlen (commands));
  close (fd);
  snprintf (line, sizeof line, "/cygdrive/c/Windows/System32/diskpart.exe /s \"$(cygpath -w %s)\" > /tmp/diskpart.log 2>&1", script);
  system (line);
  unlink (script);
}

static void
vhd_remove (void)
{
  char cmd[400];
  snprintf (cmd, sizeof cmd, "select vdisk file=\"%s\"\ndetach vdisk\n", vhd_file);
  diskpart (cmd);
  DeleteFileA (vhd_file);
}

static void
vhd_create (void)
{
  char cmd[1000], label[16], found[64], root[100], test[200];
  setvbuf (stdout, NULL, _IONBF, 0);
  snprintf (label, sizeof label, "q%d", getpid ());
  cygwin_conv_path (CCP_POSIX_TO_WIN_A, "/test", test, sizeof test);
  snprintf (vhd_file, sizeof vhd_file, "%s\\%s.vhd", test, label);
  snprintf (cmd, sizeof cmd, "create vdisk file=\"%s\" maximum=100 type=expandable\n"
	    "select vdisk file=\"%s\"\nattach vdisk\nconvert gpt noerr\n"
	    "create partition primary\ngpt attributes=0x8000000000000000\n"
	    "format fs=ntfs quick label=%s\n", vhd_file, vhd_file, label);
  diskpart (cmd);
  for (int i = 0; i < 26; i++)
    {
      snprintf (root, sizeof root, "\\\\?\\GLOBALROOT\\Device\\Harddisk%d\\Partition1\\", i);
      if (GetVolumeInformationA (root, found, sizeof found, NULL, NULL, NULL, NULL, 0)
	  && !strcasecmp (found, label))
	{
	  snprintf (vhd_dev, sizeof vhd_dev, "/dev/sd%c1", 'a' + i);
	  strcpy (vhd_dir, root);
	  atexit (vhd_remove);
	  return;
	}
    }
  puts ("no disk");
  system ("cat /tmp/diskpart.log");
  vhd_remove ();
  exit (2);
}

/* Write N bytes to a new file on the disk.  Returns how many were written.  */
static long long
vhd_write (const char *name, size_t n)
{
  char path[200];
  DWORD done = 0;
  void *buf = calloc (1, n);
  snprintf (path, sizeof path, "%s%s", vhd_dir, name);
  HANDLE h = CreateFileA (path, GENERIC_WRITE, 7, NULL, CREATE_ALWAYS, 0, NULL);
  if (h == INVALID_HANDLE_VALUE)
    {
      printf ("creating %s: Windows error %lu\n", name, GetLastError ());
      return -1;
    }
  if (!WriteFile (h, buf, n, &done, NULL))
    printf ("writing %s: Windows error %lu\n", name, GetLastError ());
  CloseHandle (h);
  free (buf);
  return done;
}

static int
quota (int cmd, int id, void *addr)
{
  int r = quotactl (QCMD (cmd, USRQUOTA), vhd_dev, id, (caddr_t) addr);
  if (r)
    printf ("quotactl %x: %s\n", cmd, strerror (errno));
  return r;
}
