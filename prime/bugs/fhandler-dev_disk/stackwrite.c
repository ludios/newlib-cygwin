/* What happens in partition_to_label_or_uuid (): DeviceIoControl () with a
   handle for asynchronous I/O without SYNCHRONIZE. Does Windows write to the
   stack after DeviceIoControl () has returned? */
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#define WIN32_NO_STATUS
#include <windows.h>
#include <winternl.h>
#include <winioctl.h>

__attribute__ ((noinline)) static int
area (int check, unsigned long long *val)
{
  volatile unsigned long long a[1024];
  int n = 0;
  if (!check)
    for (int i = 0; i < 1024; i++)
      a[i] = 0xaaaaaaaaaaaaaaaaull;
  else
    for (int i = 0; i < 1024; i++)
      if (a[i] != 0xaaaaaaaaaaaaaaaaull && n < 8)
	val[n++] = a[i];
  return n;
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  pid_t kids[4];
  for (int i = 0; i < 4; i++)
    if (!(kids[i] = fork ()))
      for (;;)
	{
	  char n[50];
	  sprintf (n, "sta%d", i);
	  int fd = open (n, O_CREAT | O_RDWR, 0600);
	  write (fd, n, 50);
	  if (i == 0)
	    ftruncate (fd, 10000000);
	  close (fd);
	  unlink (n);
	}
  WCHAR p[] = L"\\Device\\Harddisk0\\Partition3\\";
  UNICODE_STRING u;
  RtlInitUnicodeString (&u, p);
  OBJECT_ATTRIBUTES attr;
  InitializeObjectAttributes (&attr, &u, OBJ_CASE_INSENSITIVE, NULL, NULL);
  IO_STATUS_BLOCK io;
  HANDLE h;
  NTSTATUS st = NtOpenFile (&h, READ_CONTROL, &attr, &io, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0);
  static char buf[65536];
  long n = 0, fail = 0, late = 0, err = 0;
  DWORD t = GetTickCount (), got;
  while (GetTickCount () - t < 10000)
    {
      n++;
      if (DeviceIoControl (h, FSCTL_GET_NTFS_VOLUME_DATA, NULL, 0, buf, 32768, &got, NULL))
	continue;
      err = GetLastError ();
      fail++;
      area (0, NULL);
      for (volatile int i = 0; i < 50000000; i++)
	;
      unsigned long long v[8];
      int k = area (1, v);
      if (k && late++ < 3)
	for (int i = 0; i < k; i++)
	  printf ("stack changed to 0x%llx\n", v[i]);
    }
  printf ("%ld calls, %ld failed, last error %ld, %ld times the stack changed later\n", n, fail, err, late);
  for (int i = 0; i < 4; i++)
    {
      kill (kids[i], 9);
      waitpid (kids[i], NULL, 0);
    }
  system ("rm -f sta?");
  return 0;
}
