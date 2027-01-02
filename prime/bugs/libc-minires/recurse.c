/* A program turns off RES_RECURSE to ask a server only for what it knows itself. */
#include "dns.h"
int main (void)
{
  setvbuf (stdout, NULL, _IONBF, 0);
  res_init ();
  _res.options &= ~RES_RECURSE;
  unsigned char q[512] = {0};
  res_mkquery (QUERY, "www.example.com", 1, 1, NULL, 0, NULL, q, sizeof q);
  printf ("%s: without RES_RECURSE, the RD bit of the query is %d; expected 0\n", q[2] & 1 ? "BUG" : "ok", q[2] & 1);
}
