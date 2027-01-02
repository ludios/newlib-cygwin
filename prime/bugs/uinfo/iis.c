/* getpwsid() of the user of an IIS application pool finds nothing. IIS isn't
   needed: as SYSTEM, the program does what IIS does to name such a user, and
   removes the name at the end. Compile it with CC_ARGS=-ladvapi32 and ./run, which
   only prints "not SYSTEM", then run iis.sh with ADMIN=1. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pwd.h>
#include <windows.h>
#include <sddl.h>
#include <ntsecapi.h>
#include <sys/cygwin.h>
typedef struct { UNICODE_STRING dom, name; PSID sid; ULONG flags; } IN_;
typedef NTSTATUS (NTAPI *F) (int, IN_ *, PVOID *);
#define POOL_SID "S-1-5-82-11-22-33-44-55"
static void us (UNICODE_STRING *u, WCHAR *s)
{
  u->Buffer = s;
  u->Length = s ? 2 * wcslen (s) : 0;
  u->MaximumLength = s ? u->Length + 2 : 0;
}
static unsigned map (int remove, WCHAR *name, const char *sid)
{
  F f = (F) GetProcAddress (LoadLibraryA ("advapi32.dll"), "LsaManageSidNameMapping");
  IN_ in = {};
  PVOID out = NULL;
  us (&in.dom, L"IIS APPPOOL");
  us (&in.name, name);
  if (!remove)
    ConvertStringSidToSidA (sid, &in.sid);
  return f (remove, &in, &out);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  if (getuid () != 18) { puts ("not SYSTEM"); return 1; }
  unsigned a = map (0, NULL, "S-1-5-82"), b = map (0, L"uinfotest", POOL_SID);
  PSID sid;
  ConvertStringSidToSidA (POOL_SID, &sid);
  char n[300], d[300];
  DWORD nl = 300, dl = 300;
  SID_NAME_USE u = 0;
  if (!LookupAccountSidA (NULL, sid, n, &nl, d, &dl, &u))
    printf ("LookupAccountSid failed: %u %#x %#x\n", GetLastError (), a, b);
  else
    {
      struct passwd *pw = (struct passwd *) cygwin_internal (CW_GETPWSID, 0, sid);
      if (pw)
	printf ("ok %s, uid %u\n", pw->pw_name, pw->pw_uid);
      else
	printf ("BUG Windows knows %s as %s\\%s, but Cygwin finds no passwd entry for it, expected one\n", POOL_SID, d, n);
    }
  a = map (1, L"uinfotest", NULL);
  b = map (1, NULL, NULL);
  printf ("removed: %#x %#x\n", a, b);
  return 0;
}
