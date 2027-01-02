/* The data of TLSA, NAPTR, DS, DNSKEY ... records in the answer of res_query() must be what the DNS server has sent. */
#include "fake.h"
#define D(type, name, s) { type, name, s, sizeof s - 1 }
static struct { int type; const char *name, *data; int len; } t[] = {
  D (52, "TLSA", "\3\1\1abcdefghijklmnopqrstuvwxyz012345"), D (43, "DS", "\x12\x34\5\2abcdefghijklmnopqrstuvwxyz012345"),
  D (48, "DNSKEY", "\1\1\3\15abcdefgh"), D (35, "NAPTR", "\0\144\0\12\1u\7E2U+sip\0\3sip\4test\0"), D (39, "DNAME", "\5other\4host\0"),
  D (46, "RRSIG", "\0\1\15\2\0\0\0\74\1\2\3\4\1\2\3\5\x12\x34\4test\0abcdefgh"), D (47, "NSEC", "\4next\4test\0\0\1\x40"),
  D (50, "NSEC3", "\1\0\0\12\2\xaa\xbb\4abcd\0\1\x40"), D (51, "NSEC3PARAM", "\1\0\0\12\2\xaa\xbb"), D (49, "DHCID", "\0\1\1abcdefgh"),
  D (44, "SSHFP", "\4\2abcdefghijklmnopqrstuvwxyz012345"), D (257, "CAA", "\0\5issueca.test") };	/* These two are right */
#define N (sizeof t / sizeof *t)
static uc *answer (struct query *q, uc *p)
{
  int i = atoi (q->name); q->m[7] = 1;
  return put_rr (p, NULL, t[i].type, 60, t[i].data, t[i].len);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  start_server ();
  for (int i = 0; i < N; i++)
    {
      uc a[512]; char name[30]; ns_msg h; ns_rr rr;
      sprintf (name, "%d.x", i);
      int r = res_query (name, 1, t[i].type, a, sizeof a);
      if (r < 0) { printf ("BUG: %s: res_query() = %d, h_errno %d\n", t[i].name, r, h_errno); continue; }
      const uc *d = a + 12; d += dn_skipname (d, a + r) + 4; d += dn_skipname (d, a + r) + 10;	/* question, name of the record */
      int len = d[-2] << 8 | d[-1], ok = len == t[i].len && !memcmp (d, t[i].data, len);
      printf ("%s: %s: %d bytes: ", ok ? "ok" : "BUG", t[i].name, len); print_bytes (d, len);
      if (!ok) { printf ("; expected: %d bytes: ", t[i].len); print_bytes ((uc *) t[i].data, t[i].len); }
      printf ("\n");
    }
  stop_server ();
}
