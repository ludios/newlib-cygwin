/* resolver.c: what the resolver makes of the answers of a DNS server, and of
   the names in them

   test.h describes how to run them. */

#include "socket.h"
#include <arpa/nameser.h>
#include <resolv.h>

#ifdef __CYGWIN__
/* By default, the resolver asks Windows, which knows localhost itself. */

FIX (answer_id, 10, "the answer of res_send() has the id of the query")
{
  unsigned char query[512], answer[512];
  int size = res_mkquery (ns_o_query, "localhost", ns_c_in, ns_t_a, NULL, 0,
			  NULL, query, sizeof query);
  CHECK (size > 0);
  query[0] = 0x12;
  query[1] = 0x34;
  CHECK (res_send (query, size, answer, sizeof answer) > 0);
  CHECK (answer[0] == 0x12 && answer[1] == 0x34);
}
#endif
