/* A DNS server of our own in a child process, and Windows' resolver, which asks it, but only in this process. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <arpa/nameser.h>
#include <resolv.h>
#include <netdb.h>

typedef unsigned char uc;
static uc *put_name (uc *p, const char *s)	/* "a.b" */
{
  while (*s) { int n = strcspn (s, "."); *p++ = n; memcpy (p, s, n); p += n; s += n; if (*s) s++; }
  *p++ = 0; return p;
}
static uc *put16 (uc *p, int v) { *p++ = v >> 8; *p++ = v; return p; }
/* A record. name = NULL: the name of the question */
static uc *put_rr (uc *p, const char *name, int type, int ttl, const void *data, int len)
{
  if (name) p = put_name (p, name); else p = put16 (p, 0xc00c);
  p = put16 (p, type); p = put16 (p, 1); p = put16 (p, 0); p = put16 (p, ttl); p = put16 (p, len);
  memcpy (p, data, len); return p + len;
}
struct query { const char *name; int type; uc *m; /* the message */ };
/* Writes the records at p and their numbers to q->m[7], [9], [11], the rcode to q->m[3]. Returns the end, or NULL for no answer */
static uc *answer (struct query *q, uc *p);
static int verbose;
static pid_t server_pid;
static void serve (int fd, int tcp)
{
  static uc m[70000]; char name[1100]; struct sockaddr_in c;
  for (;;)
    {
      socklen_t l = sizeof c; int t = -1, r;
      if (tcp)
	{
	  t = accept (fd, (void *) &c, &l); uc h[2];
	  if (t < 0 || recv (t, h, 2, MSG_WAITALL) != 2 || (r = recv (t, m, h[0] << 8 | h[1], MSG_WAITALL)) < 12) { close (t); continue; }
	}
      else if ((r = recvfrom (fd, m, sizeof m, 0, (void *) &c, &l)) < 12) continue;
      uc *s = m + 12; char *d = name;
      while (*s) { memcpy (d, s + 1, *s); d += *s; *d++ = '.'; s += *s + 1; }
      if (d > name) d--; *d = 0;
      struct query q = { name, s[1] << 8 | s[2], m };
      s += 5; m[2] |= 0x80; m[3] = 0x80; m[6] = m[7] = m[8] = m[9] = m[10] = m[11] = 0;
      uc *e = answer (&q, s);
      if (verbose) { printf ("  [server: %s %d %s ->", tcp ? "TCP" : "UDP", q.type, name); if (verbose > 1) for (uc *x = m + 12; x < s; x++) printf (" %02x", *x); printf (" %d bytes]\n", e ? (int) (e - m) : -1); }
      if (!e) { if (tcp) close (t); continue; }
      r = e - m;
      if (tcp) { uc h[2] = { r >> 8, r }; send (t, h, 2, 0); send (t, m, r, 0); close (t); }
      else { if (r > 1200) { m[2] |= 2; m[6] = m[7] = m[8] = m[9] = m[10] = m[11] = 0; r = s - m; } sendto (fd, m, r, 0, (void *) &c, l); }
    }
}
#ifdef __CYGWIN__
#include <windows.h>
#undef ERROR
#undef NOERROR
#undef DELETE
#include <windns.h>
static DWORD server_list[2];	/* an IP4_ARRAY */
static int hook_calls;
static DNS_STATUS (WINAPI *real_query) (PCSTR, WORD, DWORD, PVOID, PDNS_RECORD *, PVOID *);
#ifndef HOOK_FUNCTION
#define HOOK_FUNCTION "DnsQuery_A"	/* or DnsQuery_UTF8, if a fix uses it */
#endif
/* What the DLL gets as DnsQuery_A: the real one, but it asks our server */
static DNS_STATUS WINAPI my_query (PCSTR name, WORD type, DWORD flags, PVOID extra, PDNS_RECORD *rr, PVOID *res)
{
  hook_calls++;
  DNS_STATUS r = real_query (name, type, flags, server_list, rr, res);
  if (verbose) printf ("  [DnsQuery_A (%s, %d): %ld, list %p]\n", name, type, (long) r, *rr);
  if (verbose) for (PDNS_RECORD x = *rr; x; x = x->pNext)
    printf ("    [%s type %d section %d len %d]\n", x->pName, x->wType, (int) x->Flags.DW & 3, x->wDataLength);
  return r;
}
/* Make GetProcAddress (dnsapi, "DnsQuery_A") return my_query, before the DLL calls it */
static void hook (void)
{
  char *b = (char *) LoadLibraryA ("dnsapi.dll"); DWORD old;
  IMAGE_NT_HEADERS *nt = (void *) (b + ((IMAGE_DOS_HEADER *) b)->e_lfanew);
  IMAGE_EXPORT_DIRECTORY *e = (void *) (b + nt->OptionalHeader.DataDirectory[0].VirtualAddress);
  DWORD *names = (void *) (b + e->AddressOfNames), *funcs = (void *) (b + e->AddressOfFunctions); WORD *ord = (void *) (b + e->AddressOfNameOrdinals);
  uc *t = NULL;
  real_query = (void *) GetProcAddress ((HMODULE) b, HOOK_FUNCTION);
  for (char *at = b + 0x1000000; !t && at < b + 0x70000000; at += 0x10000) t = VirtualAlloc (at, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
  if (!t) { printf ("no memory for the hook\n"); exit (2); }
  t[0] = 0x48; t[1] = 0xb8; void *f = my_query; memcpy (t + 2, &f, 8); t[10] = 0xff; t[11] = 0xe0;
  for (DWORD i = 0; i < e->NumberOfNames; i++)
    if (!strcmp (b + names[i], HOOK_FUNCTION))
      {
	VirtualProtect (&funcs[ord[i]], 4, PAGE_READWRITE, &old);
	funcs[ord[i]] = (char *) t - b;
	VirtualProtect (&funcs[ord[i]], 4, old, &old);
      }
}
static pid_t server_pid2;
static void start_server (void)
{
  struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons (53) };
  a.sin_addr.s_addr = htonl (0x7f000000 | (getpid () & 0xffff) << 8 | 0x35);	/* an address that nobody else uses */
  int u = socket (AF_INET, SOCK_DGRAM, 0), t = socket (AF_INET, SOCK_STREAM, 0);
  if (bind (u, (void *) &a, sizeof a) || bind (t, (void *) &a, sizeof a) || listen (t, 5)) { perror ("bind"); exit (2); }
  if (!(server_pid = fork ())) { alarm (60); serve (u, 0); }
  if (!(server_pid2 = fork ())) { alarm (60); serve (t, 1); }
  close (u); close (t);
  server_list[0] = 1; server_list[1] = a.sin_addr.s_addr;
  hook ();
}
static void stop_server (void) { kill (server_pid, 9); kill (server_pid2, 9); }
#else	/* glibc, for comparison */
static void hook (void) {}
static pid_t server_pid2;
static void start_server (void)
{
  struct sockaddr_in a = { .sin_family = AF_INET }; socklen_t l = sizeof a; int u, t;
  a.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  u = socket (AF_INET, SOCK_DGRAM, 0), t = socket (AF_INET, SOCK_STREAM, 0);
  if (bind (u, (void *) &a, sizeof a) || getsockname (u, (void *) &a, &l) || bind (t, (void *) &a, sizeof a) || listen (t, 5)) { perror ("bind"); exit (2); }
  if (!(server_pid = fork ())) { alarm (60); serve (u, 0); }
  if (!(server_pid2 = fork ())) { alarm (60); serve (t, 1); }
  close (u); close (t);
  res_init (); _res.nscount = 1; _res.nsaddr_list[0] = a;
}
static void stop_server (void) { kill (server_pid, 9); kill (server_pid2, 9); }
#endif
static void print_bytes (const uc *p, int n)
{
  for (int i = 0; i < n; i++) if (p[i] > 32 && p[i] < 127 && p[i] != '\\') putchar (p[i]); else printf ("\\%02x", p[i]);
}
