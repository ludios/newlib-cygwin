/* getservent () and getprotoent () crash if a line in the system's file lacks
   the port, the protocol or the number.  The system's file must not be changed,
   so this changes the directory's name in the memory of the DLL instead, to a
   directory of its own.  The DLL's code is the original one.  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <netdb.h>
#include <wchar.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/cygwin.h>
#include <windows.h>

static int redirect (void)
{
  WCHAR sys[MAX_PATH], own[MAX_PATH];
  int found = 0;
  int n = GetSystemDirectoryW (sys, MAX_PATH);
  wcscpy (sys + n, L"\\");
  cygwin_conv_path (CCP_POSIX_TO_WIN_W | CCP_ABSOLUTE, "sys", own, sizeof own);
  wcscat (own, L"\\");
  char *base = (char *) GetModuleHandleW (L"cygwin1.dll"), *p = base;
  MEMORY_BASIC_INFORMATION m;
  while (VirtualQuery (p, &m, sizeof m) && m.AllocationBase == base)
    {
      if (m.State == MEM_COMMIT && (m.Protect & (PAGE_READWRITE | PAGE_WRITECOPY)))
	for (char *q = m.BaseAddress; q + sizeof sys <= (char *) m.BaseAddress + m.RegionSize; q += 2)
	  if (!memcmp (q, sys, (wcslen (sys) + 1) * sizeof (WCHAR)))
	    {
	      wcscpy ((WCHAR *) q, own);
	      found++;
	    }
      p = (char *) m.BaseAddress + m.RegionSize;
    }
  return found;
}

static void test (int proto, const char *what, const char *content, int len)
{
  const char *name = proto ? "sys/drivers/etc/protocol" : "sys/drivers/etc/services";
  FILE *f = fopen (name, "wb");
  fwrite (content, 1, len, f);
  fclose (f);
  pid_t pid = fork ();
  if (!pid)
    {
      struct servent *s;
      struct protoent *p;
      if (!redirect ())
	_exit (77);
      if (proto)
	while ((p = getprotoent ()))
	  {
	    if (!strcmp (p->p_name, "good"))
	      _exit (0);
	  }
      else
	while ((s = getservent ()))
	  {
	    if (!strcmp (s->s_name, "good"))
	      _exit (0);
	  }
      _exit (1);
    }
  int st;
  waitpid (pid, &st, 0);
  printf ("%s %s, %s: ", st ? "BUG" : "ok", proto ? "getprotoent ()" : "getservent ()", what);
  if (WIFSIGNALED (st))
    printf ("signal %d (%s)", WTERMSIG (st), strsignal (WTERMSIG (st)));
  else
    printf ("exit status %d", WEXITSTATUS (st));
  printf (", expected: exit status 0, as it goes on to the good line\n");
}
#define TEST(p, w, c) test (p, w, c, sizeof c - 1)

int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  mkdir ("sys", 0777); mkdir ("sys/drivers", 0777); mkdir ("sys/drivers/etc", 0777);
  TEST (0, "only good lines", "good 5/tcp\r\n");
  TEST (0, "line without a port", "foo\r\ngood 5/tcp\r\n");
  TEST (0, "line without a protocol", "foo 1234\r\ngood 5/tcp\r\n");
  TEST (0, "UTF-8 BOM before a comment", "\xef\xbb\xbf# Copyright\r\ngood 5/tcp\r\n");
  TEST (0, "comment that starts with //", "// my services\r\ngood 5/tcp\r\n");
  TEST (1, "only good lines", "good 5 GOOD\r\n");
  TEST (1, "line without a number", "foo\r\ngood 5 GOOD\r\n");
  TEST (1, "UTF-8 BOM before a comment", "\xef\xbb\xbf# Copyright\r\ngood 5 GOOD\r\n");
}
