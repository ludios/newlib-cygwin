/* dn_expand() of labels that contain a dot or a 0, which must be escaped */
#include "dns.h"
static void check (const char *what, const char *wire, int len, const char *expected)
{
  char s[256] = "";
  int r = dn_expand ((void *) wire, (void *) (wire + len), (void *) wire, s, sizeof s);
  printf ("%s: %s: dn_expand() returned %d, \"%s\"; expected \"%s\"\n", strcmp (s, expected) ? "BUG" : "ok", what, r, s, expected);
}
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  static const char zero[] = "\022www.good.example\0x\4evil\4test";
  static const char dot[] = "\010john.doe\7example\3com";
  check ("a label with a 0", zero, sizeof zero, "www\\.good\\.example\\000x.evil.test");
  check ("the mailbox john.doe@example.com", dot, sizeof dot, "john\\.doe.example.com");
  unsigned char m[256]; int r = dn_comp ("john\\.doe.example.com", m, sizeof m, NULL, NULL);
  printf ("%s: dn_comp() of \"john\\\\.doe.example.com\": length of the first label %d, expected 8\n", m[0] == 8 ? "ok" : "BUG", m[0]);
}
