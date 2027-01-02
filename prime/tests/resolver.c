/* resolver.c: what the resolver makes of the answers of a DNS server, and of
   the names in them

   test.h describes how to run them. */

#include "socket.h"
#include <arpa/nameser.h>
#include <resolv.h>

/* The name that all queries are about.  The records of an answer begin at
   RECORDS_AT, behind the question. */
#define NAME "www.old.test"
#define RECORDS_AT 30

/* ---- Queries ---- */

static uint16_t
new_id (void)
{
  unsigned char query[512];
  CHECK (res_mkquery (ns_o_query, NAME, ns_c_in, ns_t_a, NULL, 0, NULL, query,
		      sizeof query) == RECORDS_AT);
  return query[0] << 8 | query[1];
}

static void
write_id (void *fd)
{
  uint16_t id = new_id ();
  CHECK (write (*(int *) fd, &id, sizeof id) == sizeof id);
}

FIX (random_ids, 10, "the ids of queries are random")
{
  uint16_t ids[3];
  int fds[2];

  /* The first query of each program */
  CHECK (pipe (fds) == 0);
  for (int i = 0; i < 3; i++)
    {
      CHECK (succeeds (start_child (write_id, &fds[1])));
      CHECK (read (fds[0], &ids[i], sizeof ids[i]) == sizeof ids[i]);
    }
  CHECK (ids[0] != ids[1] || ids[0] != ids[2]);

  for (int i = 0; i < 3; i++)
    {
      CHECK (res_init () == 0);
      ids[i] = new_id ();
    }
  CHECK (ids[0] != ids[1] || ids[0] != ids[2]);
}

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
