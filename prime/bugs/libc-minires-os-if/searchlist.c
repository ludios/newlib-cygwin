/* A DNS suffix search list with Chinese names in the registry (simulated by changing what
   RtlQueryRegistryValues() returns to cygwin1.dll) must get into _res.dnsrch, without garbage. */
#include "fake.h"
#include <locale.h>
#include <winternl.h>
static uc *answer (struct query *q, uc *p) { return NULL; }
typedef struct { PVOID routine; ULONG flags; PWSTR name; PVOID ctx; ULONG t; PVOID d; ULONG l; } TAB;
static NTSTATUS (NTAPI *real_reg) (ULONG, PCWSTR, TAB *, PVOID, PVOID);
static PCWSTR v_ns, v_dhcp, v_search;
static NTSTATUS NTAPI my_reg (ULONG rel, PCWSTR path, TAB *tab, PVOID c, PVOID e)
{
  NTSTATUS r = real_reg (rel, path, tab, c, e);
  BOOLEAN (NTAPI *create) (UNICODE_STRING *, PCWSTR) = (void *) GetProcAddress (GetModuleHandleA ("ntdll.dll"), "RtlCreateUnicodeString");
  for (; r >= 0 && tab->name; tab++)
    {
      UNICODE_STRING *u = tab->ctx;
      if (!wcscmp (tab->name, L"NameServer")) { if (v_ns) create (u, v_ns); }
      if (!wcscmp (tab->name, L"DhcpNameServer")) { if (v_dhcp) create (u, v_dhcp); }
      if (!wcscmp (tab->name, L"SearchList")) { if (v_search) create (u, v_search); }
    }
  return r;
}
static void *iat (HMODULE m, const char *fn, void *repl)
{
  char *b = (char *) m; IMAGE_NT_HEADERS *nt = (void *) (b + ((IMAGE_DOS_HEADER *) b)->e_lfanew);
  IMAGE_IMPORT_DESCRIPTOR *d = (void *) (b + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
  for (; d->Name; d++)
    for (IMAGE_THUNK_DATA *n = (void *) (b + d->OriginalFirstThunk), *f = (void *) (b + d->FirstThunk); n->u1.AddressOfData; n++, f++)
      if (!(n->u1.Ordinal >> 63) && !strcmp (((IMAGE_IMPORT_BY_NAME *) (b + n->u1.AddressOfData))->Name, fn))
	{ DWORD o; void *old = (void *) f->u1.Function; VirtualProtect (f, 8, PAGE_READWRITE, &o); f->u1.Function = (ULONG_PTR) repl; VirtualProtect (f, 8, o, &o); return old; }
  return NULL;
}

static void dirty (void) { char x[20000]; memset (x, 'X', sizeof x); asm volatile ("" : : "r" (x) : "memory"); }
static void test (const char *locale)
{
  static const char want[] = "\344\270\255\345\233\275\345\205\254\345\217\270.\344\270\255\345\233\275";
  setlocale (LC_ALL, locale); dirty (); res_init ();
  const char *s = _res.dnsrch[0]; int ok = s && !strcmp (s, want);
  printf ("%s: locale %s: search list: ", ok ? "ok" : "BUG", locale);
  if (s) print_bytes ((uc *) s, strlen (s)); else printf ("(empty)");
  printf ("; expected: "); print_bytes ((uc *) want, sizeof want - 1); printf ("\n");
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  real_reg = iat (GetModuleHandleA ("cygwin1.dll"), "RtlQueryRegistryValues", my_reg);
  v_search = L"\u4e2d\u56fd\u516c\u53f8.\u4e2d\u56fd";
  test ("C.UTF-8"); test ("C"); test ("en_US.ISO-8859-1");
}
