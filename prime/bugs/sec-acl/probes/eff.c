#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <cygwin/acl.h>
#include <windows.h>
#include <aclapi.h>

static int eff (HANDLE tok, const char *f)
{
  PSECURITY_DESCRIPTOR sd;
  if (GetNamedSecurityInfoA (f, SE_FILE_OBJECT, 7, NULL, NULL, NULL, NULL, &sd)) { puts ("gnsi"); return -1; }
  GENERIC_MAPPING gm = { FILE_GENERIC_READ, FILE_GENERIC_WRITE, FILE_GENERIC_EXECUTE, FILE_ALL_ACCESS };
  char ps[1000]; DWORD pl = 1000, acc = 0; BOOL ok = FALSE;
  if (!AccessCheck (sd, tok, MAXIMUM_ALLOWED, &gm, (PRIVILEGE_SET *) ps, &pl, &acc, &ok)) { printf ("ac %d\n", (int) GetLastError ()); return -1; }
  LocalFree (sd);
  if (!ok) acc = 0;
  return !!(acc & FILE_READ_DATA) * 4 | !!(acc & FILE_WRITE_DATA) * 2 | !!(acc & FILE_EXECUTE);
}
int main (int argc, char **argv)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  HANDLE t, tok; OpenProcessToken (GetCurrentProcess (), TOKEN_QUERY | TOKEN_DUPLICATE, &t); DuplicateToken (t, SecurityImpersonation, &tok);
  const char *f = "eff.f"; unlink (f); close (open (f, O_CREAT | O_RDWR, 0644));
  int owner = argc > 1 ? atoi (argv[1]) : 197109;
  if (chown (f, owner, 545)) printf ("chown %d\n", errno);
  int mem[] = { 197121, 11, 4, 547, 546 }; /* member of the first 3 */
  int me = getuid (), bad = 0, more = 0, less = 0;
  srand (2);
  for (int it = 0; it < 2000; ++it)
    {
      aclent_t a[20]; int n = 0, mask = 7, mp = -1, gp = 0, gm, x = 0;
      a[n++] = (aclent_t) { USER_OBJ, -1, rand () & 7 };
      a[n++] = (aclent_t) { GROUP_OBJ, -1, rand () & 7 };
      a[n++] = (aclent_t) { OTHER_OBJ, -1, rand () & 7 };
      int exp; gp = a[1].a_perm; gm = 1;
      if (rand () & 1) { a[n++] = (aclent_t) { USER, me, mp = rand () & 7 }; x = 1; }
      for (int i = 0; i < 5; ++i) if (!(rand () % 4)) { a[n++] = (aclent_t) { GROUP, mem[i], rand () & 7 }; x = 1; if (i < 3) gp |= a[n - 1].a_perm; }
      if (x || (rand () & 1)) a[n++] = (aclent_t) { CLASS_OBJ, -1, mask = rand () & 7 };
      if (owner == me) exp = a[0].a_perm; else if (mp >= 0) exp = mp & mask; else exp = gp & mask;
      if (acl (f, SETACL, n, a)) { printf ("setacl %d\n", errno); continue; }
      int got = eff (tok, f);
      if (got != exp) { more += !!(got & ~exp); less += !!(exp & ~got); if (bad++ < 8) { printf ("expected %o, got %o:", exp, got); for (int i = 0; i < n; ++i) printf (" %x:%d:%o", a[i].a_type, (int) a[i].a_id, a[i].a_perm); puts (""); } }
    }
  printf ("%d of 2000 differ, %d allow more, %d less\n", bad, more, less);
  unlink (f);
  return 0;
}
