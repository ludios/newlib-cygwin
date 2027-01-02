/* If Windows knows no IPv4 DNS server (simulated by changing the result of GetNetworkParams()),
   and /etc/resolv.conf has none, res_init() must not invent one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <resolv.h>
#include <netdb.h>
#include <windows.h>
typedef struct S { struct S *next; char ip[16], mask[16]; DWORD ctx; } S;
typedef struct { char host[132], domain[132]; S *cur; S list; } INFO;	/* FIXED_INFO */
static DWORD (WINAPI *real) (INFO *, ULONG *);
static DWORD WINAPI my (INFO *i, ULONG *l)
{
  DWORD r = real (i, l);
  if (!r) { printf ("  [GetNetworkParams: server \"%s\" -> \"\"]\n", i->list.ip); i->list.ip[0] = 0; i->list.next = NULL; }
  return r;
}
static void hook (const char *dll, const char *fn, void *f)
{
  char *b = (char *) LoadLibraryA (dll); DWORD old;
  IMAGE_NT_HEADERS *nt = (void *) (b + ((IMAGE_DOS_HEADER *) b)->e_lfanew);
  IMAGE_EXPORT_DIRECTORY *e = (void *) (b + nt->OptionalHeader.DataDirectory[0].VirtualAddress);
  DWORD *names = (void *) (b + e->AddressOfNames), *funcs = (void *) (b + e->AddressOfFunctions); WORD *ord = (void *) (b + e->AddressOfNameOrdinals);
  unsigned char *t = NULL;
  for (char *at = b + 0x1000000; !t && at < b + 0x70000000; at += 0x10000) t = VirtualAlloc (at, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
  t[0] = 0x48; t[1] = 0xb8; memcpy (t + 2, &f, 8); t[10] = 0xff; t[11] = 0xe0;
  for (DWORD i = 0; i < e->NumberOfNames; i++)
    if (!strcmp (b + names[i], fn)) { VirtualProtect (&funcs[ord[i]], 4, PAGE_READWRITE, &old); funcs[ord[i]] = (char *) t - b; VirtualProtect (&funcs[ord[i]], 4, old, &old); }
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  real = (void *) GetProcAddress (LoadLibraryA ("iphlpapi.dll"), "GetNetworkParams");
  hook ("iphlpapi.dll", "GetNetworkParams", my);
  FILE *f = fopen ("/etc/resolv.conf", "w"); fputs ("search corp.example\n", f); fclose (f);
  errno = 0;
  int r = res_init (), e = errno, n = _res.nscount;
  const char *ip = n > 0 ? inet_ntoa (_res.nsaddr_list[0].sin_addr) : "";
  printf ("%s: res_init() = %d, errno %d, servers: %d %s; expected: none, or one from the registry\n", strcmp (ip, "255.255.255.255") ? "ok" : "BUG", r, e, n, ip);
  unsigned char a[512]; errno = 0;
  r = res_query ("example.com", 1, 1, a, sizeof a); printf ("res_query %d, h_errno %d, errno %s\n", r, h_errno, strerror (errno));
  unlink ("/etc/resolv.conf");
}
