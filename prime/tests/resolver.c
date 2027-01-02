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

/* ---- Names in messages ---- */

/* Call dn_expand() for a name in a message.  Return the text, or NULL. */
static const char *
expand (const unsigned char *message, int size, int name_at)
{
  static char text[NS_MAXDNAME];
  int length = dn_expand (message, message + size, message + name_at, text,
			  sizeof text);
  CHECK (length == dn_skipname (message + name_at, message + size)
	 || length == -1);
  return length == -1 ? NULL : text;
}

FIX (cut_off, 5, "dn_expand() and dn_skipname() notice the end of the message")
{
  /* The second name is "www.old". */
  static const unsigned char message[] = "\3old\0\3www\xc0";
  const int size = sizeof message;
  CHECK (strcmp (expand (message, size, 0), "old") == 0);
  CHECK (strcmp (expand (message, size, 5), "www.old") == 0);
  for (int i = 0; i < 5; i++)
    {
      CHECK (!expand (message, i, 0));
      CHECK (dn_skipname (message, message + i) == -1);
    }
  for (int i = 5; i < size; i++)
    {
      CHECK (!expand (message, i, 5));
      CHECK (dn_skipname (message + 5, message + i) == -1);
    }
}

FIX (loop, 5, "dn_expand() fails if a name contains itself")
{
  static const unsigned char pointer[] = { 0xc0, 0 },
			     label[] = { 1, 'x', 0xc0, 0 };
  CHECK (!expand (pointer, sizeof pointer, 0));
  CHECK (!expand (label, sizeof label, 0));
}

FIX (long_name, 5, "dn_expand() fails if a name has more than 255 bytes")
{
  unsigned char message[257] = "";
  for (int i = 0; i < 254; i += 2)
    {
      memcpy (message + i, "\1x", 2);
    }
  CHECK (strlen (expand (message, sizeof message, 0)) == 253);
  message[254] = 1;
  CHECK (!expand (message, sizeof message, 0));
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
