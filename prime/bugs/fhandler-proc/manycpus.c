/* /proc/cpuinfo on a computer with many CPUs: format_proc_cpuinfo() writes all
   of it into a buffer of 32768 bytes.  This program makes its own copies of
   RtlCheckRegistryKey() and SetThreadGroupAffinity() say that there are N CPUs;
   the DLL is unchanged.  The CPU of the VM has few flags, so 192 of its CPUs need
   as much text as about 140 real ones of the same kind.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <mntent.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <wchar.h>
#include <windows.h>

static int cpus, real_cpus;

static LONG WINAPI
check_key (ULONG relative, WCHAR *path)
{
  WCHAR *p = wcsrchr (path, L'\\') + 1;
  int n = 0;
  for (WCHAR *q = p; *q; q++)
    n = n * 10 + *q - '0';
  if (n >= cpus)
    return 0xC0000034;
  n %= real_cpus;
  if (n >= 10)
    *p++ = '0' + n / 10;
  *p++ = '0' + n % 10;
  *p = 0;
  return 0;
}

static BOOL WINAPI
set_affinity (HANDLE thread, const void *new, void *old)
{
  return TRUE;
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

int
main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  cpus = argc > 1 ? atoi (argv[1]) : 192;
  real_cpus = sysconf (_SC_NPROCESSORS_ONLN);
  pid_t pid = fork ();
  if (!pid)
    {
      static char buf[1 << 20];
      int len = 0, r, n = 0;
      replace ("ntdll.dll", "RtlCheckRegistryKey", check_key);
      replace ("kernelbase.dll", "SetThreadGroupAffinity", set_affinity);
      int fd = open ("/proc/cpuinfo", O_RDONLY);
      while ((r = read (fd, buf + len, sizeof buf - 1 - len)) > 0)
	len += r;
      close (fd);
      for (char *p = buf; (p = strstr (p, "processor\t")); p++)
	n++;
      printf ("%s: the text for %d CPUs has %d bytes, and the buffer 32768\n", len > 32768 ? "BUG" : "ok", n, len);
      char name[PATH_MAX];
      struct stat st;
      printf ("stat: %d\n", stat ("/usr/bin/awk", &st));
      printf ("realpath: %s\n", realpath ("/usr/bin/awk", name));
      DIR *d = opendir ("/usr/bin");
      printf ("readdir: %p\n", readdir (d));
      closedir (d);
      FILE *f = setmntent ("/etc/mtab", "r");
      printf ("getmntent: %p\n", getmntent (f));
      endmntent (f);
      printf ("mkdir: %d\n", mkdir ("dir", 0755));
      printf ("rename: %d\n", rename ("dir", "dir2"));
      printf ("rmdir: %d\n", rmdir ("dir2"));
      printf ("system: %d\n", system ("echo hello"));
      _exit (0);
    }
  int status;
  waitpid (pid, &status, 0);
  printf ("%s: status of a program that reads /proc/cpuinfo with %d CPUs: 0x%x, expected 0\n",
	  status ? "BUG" : "ok", cpus, status);
}
