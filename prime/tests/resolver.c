/* resolver.c: what the resolver makes of the answers of a DNS server, and of
   the names in them

   test.h describes how to run them. */

#include "socket.h"
#ifdef __CYGWIN__
#include <windns.h>
#endif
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

/* Call dn_comp(), and compare the result.  size is -1 if it has to fail. */
static void
check_compress (const char *text, const void *expected, int size)
{
  unsigned char name[256];
  CHECK (dn_comp (text, name, sizeof name, NULL, NULL) == size);
  CHECK (size == -1 || memcmp (name, expected, size) == 0);
}

FIX (escapes, 5, "dn_expand() escapes characters, and dn_comp() decodes them")
{
  static const unsigned char name[] = "\22www.good.example\0x\4evil\4test";
  static const char text[] = "www\\.good\\.example\\000x.evil.test";
  const int size = sizeof name;
  char buffer[sizeof text];

  CHECK (strcmp (expand (name, size, 0), text) == 0);
  check_compress (text, name, size);
  CHECK (dn_expand (name, name + size, name, buffer, sizeof text) == size);
  CHECK (dn_expand (name, name + size, name, buffer, sizeof text - 1) == -1);

  for (int c = 0; c < 256; c++)
    {
      unsigned char label[] = { 1, c, 0 };
      const char *s = expand (label, sizeof label, 0);
      CHECK (strlen (s) == (c <= ' ' || c > '~' ? 4
			    : strchr ("\".;\\()@$", c) ? 2 : 1));
      check_compress (s, label, sizeof label);
    }
  check_compress ("\\a\\046b", "\3a.b", 5);
  check_compress ("a\\", NULL, -1);
  check_compress ("a\\04", NULL, -1);
  check_compress ("a\\256", NULL, -1);
}

FIX (escaped_pointer, 5, "dn_comp() finds a name with escapes in the message")
{
  unsigned char message[64], *names[4] = { message };
  unsigned char *p = message + 12, **end = names + 4;
  memset (message, 0, sizeof message);
  CHECK (dn_comp ("a\\.b.test", p, 40, names, end) == 10);
  CHECK (dn_comp ("x.a\\046b.test", p + 10, 30, names, end) == 4);
  CHECK (memcmp (p, "\3a.b\4test\0\1x\xc0\x0c", 14) == 0);
  CHECK (dn_comp ("a.b.test", p + 14, 26, names, end) == 6);
  CHECK (memcmp (p + 14, "\1a\1b\xc0\x10", 6) == 0);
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

/* What the last query asked Windows for, and the records that it gets */
static char queried_name[300];
static DNS_RECORDA *windows_records;

static DNS_STATUS WINAPI
fake_query (PCSTR name, WORD type UNUSED, DWORD options UNUSED,
	    PVOID extra UNUSED, PDNS_RECORD *records, PVOID *reserved UNUSED)
{
  snprintf (queried_name, sizeof queried_name, "%s", name);
  *records = (PDNS_RECORD) windows_records;
  return 0;
}

static void WINAPI
fake_free (PVOID data UNUSED, DNS_FREE_TYPE type UNUSED)
{
}

/* Let a function of Windows' resolver jump to another one, in this process. */
static void
replace (const char *name, void *function)
{
  char code[] = "\x48\xb8--------\xff\xe0";	/* mov rax, FUNCTION; jmp rax */
  void *old = GetProcAddress (LoadLibraryA ("dnsapi.dll"), name);
  DWORD protection;
  CHECK (old);
  memcpy (code + 2, &function, 8);
  CHECK (VirtualProtect (old, 12, PAGE_EXECUTE_READWRITE, &protection));
  memcpy (old, code, 12);
}

static void
fake_windows (DNS_RECORDA *records)
{
  windows_records = records;
  replace ("DnsQuery_A", fake_query);
  replace ("DnsFree", fake_free);
}

FIX (windows_names, 10, "names get escaped from Windows, but not for it")
{
  DNS_RECORDA record = { .pName = "c.test", .wType = DNS_TYPE_PTR,
			 .wDataLength = sizeof (DNS_PTR_DATAA),
			 .Flags.DW = DnsSectionAnswer,
			 .Data.PTR.pNameHost = "x\\046 y.test" };
  unsigned char answer[512];
  fake_windows (&record);
  /* The first query takes the name out of a message, the second one not. */
  for (int i = 0; i < 2; i++)
    {
      int size = res_query ("a\\032\\(b\\).test", ns_c_in, ns_t_ptr, answer,
			    sizeof answer);
      CHECK (size > 36);
      CHECK (strcmp (queried_name, "a (b).test") == 0);
      CHECK (strcmp (expand (answer, size, 36), "x\\\\046\\032y.test") == 0);
    }
  /* Windows would look up a.b.test. */
  CHECK (res_query ("a\\.b.test", ns_c_in, ns_t_ptr, answer, sizeof answer)
	 == -1);
}
#endif
