/* /proc/swaps on a computer without a page file.  Then NtQuerySystemInformation
   (SystemPagefileInformation) succeeds, sets TotalSize to 0, and leaves the rest
   of the buffer alone (see PH_FIRST_PAGEFILE in System Informer's phnative.h).
   As the VM has a page file, this program makes its own copy of that function do
   the same; the DLL is unchanged.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <windows.h>

static LONG WINAPI
query (ULONG class, void *info, ULONG len, ULONG *ret)
{
  if (class != 18)
    return 0xC0000003;			/* STATUS_INVALID_INFO_CLASS */
  ((ULONG *) info)[1] = 0;		/* TotalSize */
  if (ret)
    *ret = 0;
  return 0;
}

static void
replace (const char *dll, const char *name, void *with)
{
  unsigned char *f = (unsigned char *) GetProcAddress (GetModuleHandleA (dll), name);
  DWORD old;
  VirtualProtect (f, 12, PAGE_EXECUTE_READWRITE, &old);
  f[0] = 0x48; f[1] = 0xb8;		/* mov $with,%rax */
  memcpy (f + 2, &with, 8);
  f[10] = 0xff; f[11] = 0xe0;		/* jmp *%rax */
  VirtualProtect (f, 12, old, &old);
}

static void
test (const char *what)
{
  char buf[65536];
  errno = 0;
  int fd = open ("/proc/swaps", O_RDONLY), err = errno, lines = 0;
  ssize_t r = fd < 0 ? -1 : read (fd, buf, sizeof buf - 1);
  for (int i = 0; i < r; i++)
    lines += buf[i] == '\n';
  buf[r > 0 ? r : 0] = 0;
  printf ("%s: %s: open (\"/proc/swaps\") = %d, errno %d, %d lines, expected only the line with the titles\n%s",
	  lines == 1 ? "ok" : "BUG", what, fd, fd < 0 ? err : 0, lines, buf);
  close (fd);
}

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  replace ("ntdll.dll", "NtQuerySystemInformation", query);
  test ("fresh memory");
  /* what a program does before it gets here: use and free memory */
  void *p = malloc (512), *q = malloc (512);
  memset (p, 'A', 512);
  free (p);
  test ("used memory");
}
