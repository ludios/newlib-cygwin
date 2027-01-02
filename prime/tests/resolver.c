/* resolver.c: what the resolver makes of the answers of a DNS server, and of
   the names in them

   test.h describes how to run them. */

#include "socket.h"
#ifdef __CYGWIN__
#include <windns.h>
#endif
#include <arpa/nameser.h>
#include <netdb.h>
#include <resolv.h>
#include <sys/resource.h>

/* The name that most queries are about.  In each message, it is at NAME_AT.
   The records of an answer begin at RECORDS_AT, behind the question. */
#define NAME "www.old.test"
#define NAME_AT 12
#define RECORDS_AT 30

/* ---- A DNS server ---- */

/* What the server sends after the question */
static struct
{
  int udp, tcp, count, size;
  unsigned char records[2048];
  bool truncated;
  int client_port;		/* Where the last query came from */
} dns;

/* name_at: where the name of the record is in the message */
static void
add_record (int name_at, int type, const void *data, int size)
{
  unsigned char header[] = { 0xc0, name_at, 0, type, 0, ns_c_in,
			     0, 0, 0, 60, 0, size };
  memcpy (dns.records + dns.size, header, sizeof header);
  memcpy (dns.records + dns.size + sizeof header, data, size);
  dns.size += sizeof header + size;
  dns.count++;
}

/* Turn a query into an answer, and return its size. */
static int
make_answer (unsigned char *message, bool truncated)
{
  message[2] |= truncated ? 0x82 : 0x80;
  message[3] = 0x80;
  message[7] = dns.count;
  message[11] = 0;		/* glibc might have added a record. */
  memcpy (message + RECORDS_AT, dns.records, dns.size);
  return RECORDS_AT + dns.size;
}

static void *
answer_queries (void *unused UNUSED)
{
  unsigned char message[4096];
  struct sockaddr_in client;
  socklen_t size = sizeof client;
  while (recvfrom (dns.udp, message, sizeof message, 0,
		   (struct sockaddr *) &client, &size) >= RECORDS_AT)
    {
      int answer_size = make_answer (message, dns.truncated);
      dns.client_port = ntohs (client.sin_port);
      CHECK (sendto (dns.udp, message, answer_size, 0,
		     (struct sockaddr *) &client, size) == answer_size);
    }
  return NULL;
}

/* Start the server, and let the resolver ask it. */
static void
start_dns (void)
{
  do
    {
      dns.udp = new_server (SOCK_DGRAM);
      dns.tcp = new_socket (SOCK_STREAM);
    }
  while (bind (dns.tcp, (struct sockaddr *) &server, sizeof server) != 0);
  CHECK (listen (dns.tcp, 10) == 0);
  start_thread (answer_queries, NULL);

  CHECK (res_init () == 0);
#ifdef __CYGWIN__
  _res.qhook = NULL;		/* This would ask Windows. */
#endif
  _res.nscount = 1;
  _res.nsaddr_list[0] = server;
}

/* ---- Queries ---- */

static int
ask (void)
{
  unsigned char answer[512];
  int size = res_query (NAME, ns_c_in, ns_t_a, answer, sizeof answer);
  CHECK (size == -1
	 || memcmp (answer + RECORDS_AT, dns.records, dns.size) == 0);
  return size;
}

/* Get a query by TCP.  It begins with its size in 2 bytes.  Return the socket
   of the connection. */
static int
accept_query (unsigned char *message)
{
  int fd = accept (dns.tcp, NULL, NULL);
  CHECK (fd >= 0);
  CHECK (recv (fd, message, 2 + RECORDS_AT, MSG_WAITALL) == 2 + RECORDS_AT);
  return fd;
}

static void *
answer_with_tcp (void *unused UNUSED)
{
  unsigned char message[4096];
  int fd = accept_query (message);
  int size = make_answer (message + 2, false);
  message[0] = size >> 8;
  message[1] = size;
  CHECK (send (fd, message, 1, 0) == 1);
  sleep_ms (50);
  CHECK (send (fd, message + 1, size + 1, 0) == size + 1);
  return NULL;
}

TEST (answer, 20, "res_query() gets answers with UDP and TCP")
{
  add_record (NAME_AT, ns_t_a, "\300\0\2\1", 4);
  start_dns ();
  CHECK (ask () == RECORDS_AT + 16);
  dns.truncated = true;		/* The resolver has to ask again with TCP. */
  start_thread (answer_with_tcp, NULL);
  CHECK (ask () == RECORDS_AT + 16);
}

static void *
hang_up (void *unused UNUSED)
{
  unsigned char message[4096];
  while (close (accept_query (message)) == 0)
    {
    }
  return NULL;
}

FIX (tcp_closed, 20, "res_query() fails if the server closes the connection")
{
  dns.truncated = true;
  start_dns ();
  start_thread (hang_up, NULL);
  CHECK (ask () == -1 && h_errno == TRY_AGAIN);
}

static void *
hang_up_at_once (void *unused UNUSED)
{
  while (close (accept (dns.tcp, NULL, NULL)) == 0)
    {
    }
  return NULL;
}

RARE (tcp_closed_at_once, 30, "that doesn't end the program with SIGPIPE")
{
  dns.truncated = true;
  start_dns ();
  start_thread (hang_up_at_once, NULL);
  for (int i = 0; i < 50; i++)
    {
      CHECK (ask () == -1 && h_errno == TRY_AGAIN);
    }
}

#ifdef __CYGWIN__
FIX (tcp_silent, 20, "res_query() doesn't wait forever for the answer by TCP")
{
  /* glibc does. */
  dns.truncated = true;
  start_dns ();
  _res.retrans = _res.retry = 1;
  CHECK (ask () == -1 && h_errno == TRY_AGAIN);
}

FIX (no_server, 10, "res_query() fails if there is no name server")
{
  CHECK (res_init () == 0);
  _res.qhook = NULL;
  _res.nscount = 0;
  CHECK (ask () == -1 && h_errno == NETDB_INTERNAL);
}

static DWORD WINAPI
ask_twice (void *unused UNUSED)
{
  ask ();
  ask ();
  return 0;
}

FIX (windows_thread, 10, "threads made with CreateThread() can use it, too")
{
  start_dns ();
  int fd = dup (0);
  HANDLE thread = CreateThread (NULL, 0, ask_twice, NULL, 0, NULL);
  CHECK (thread && WaitForSingleObject (thread, 9000) == WAIT_OBJECT_0);
  CHECK (dup (0) == fd + 1);
}
#endif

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

FIX (random_ports, 20, "each query comes from another random port")
{
  int jumps = 0;
  start_dns ();
  ask ();
  for (int i = 0; i < 5; i++)
    {
      int last = dns.client_port;
      ask ();
      jumps += abs (dns.client_port - last) > 100;
    }
  CHECK (jumps >= 2);
}

FIX (own_socket, 20, "res_query() opens and closes only a socket of its own")
{
  const struct rlimit limit = { 1200, 1200 };
  int fd;

#ifdef __CYGWIN__		/* glibc no longer has this function. */
  res_close ();
  CHECK (fcntl (0, F_GETFD) != -1);
#endif

  add_record (NAME_AT, ns_t_a, "\300\0\2\1", 4);
  start_dns ();
  CHECK ((fd = dup (0)) >= 0);
  CHECK (ask () == RECORDS_AT + 16);
  CHECK (dup (0) == fd + 1);

  /* The socket gets a number that is too large for an fd_set. */
  CHECK (setrlimit (RLIMIT_NOFILE, &limit) == 0);
  while (dup (0) < 1100)
    {
    }
  CHECK (ask () == RECORDS_AT + 16);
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

FIX (names_array, 5, "dn_comp() doesn't write behind its array of names")
{
  unsigned char message[64], *names[5] = { message };
  names[4] = message + 1;
  for (int i = 0; i < 5; i++)
    {
      char name[] = { 'a' + i, 0 };
      CHECK (dn_comp (name, message + 12 + 3 * i, 3, names, names + 4) == 3);
    }
  CHECK (names[4] == message + 1);
}

FIX (far_names, 5, "dn_comp() doesn't point to names that are too far away")
{
  static unsigned char message[0x5000];
  unsigned char *names[20] = { message }, *p = message + 0x4123;
  /* A pointer has 14 bits, so this is where one to P would point to. */
  CHECK (dn_comp ("wrong.test", message + 0x123, 20, names, names + 20) == 12);
  for (int i = 0; i < 2; i++)
    {
      int size = dn_comp ("right.name", p, 20, names, names + 20);
      CHECK (size > 0);
      CHECK (strcmp (expand (message, sizeof message, p - message),
		     "right.name") == 0);
      p += size;
    }
}

#ifdef __CYGWIN__
/* ---- gethostbyname2() ---- */

/* On Linux, it might not ask our server, but e.g. nscd. */

/* Add a record which says that www.old.test is an alias for www.new.test.
   Return where the latter is in the message. */
static int
add_alias (void)
{
  add_record (NAME_AT, ns_t_cname, "\3www\3new\300\24", 10);
  return RECORDS_AT + dns.size - 10;
}

static void
add_address (int name_at, int last_byte)
{
  unsigned char address[] = { 192, 0, 2, last_byte };
  add_record (name_at, ns_t_a, address, sizeof address);
}

/* Check that gethostbyname2() returns the alias, and the addresses 192.0.2.1
   and 192.0.2.2. */
static void
check_host (void)
{
  struct hostent *host = gethostbyname2 (NAME, AF_INET);
  CHECK (host && strcmp (host->h_name, "www.new.test") == 0);
  CHECK (strcmp (host->h_aliases[0], NAME) == 0 && !host->h_aliases[1]);
  CHECK (memcmp (host->h_addr_list[0], "\300\0\2\1", 4) == 0);
  CHECK (memcmp (host->h_addr_list[1], "\300\0\2\2", 4) == 0);
  CHECK (!host->h_addr_list[2]);
}

TEST (host, 10, "gethostbyname2() returns aliases and addresses")
{
  int name_at = add_alias ();
  add_address (name_at, 1);
  add_address (name_at, 2);
  start_dns ();
  check_host ();
}

FIX (other_records, 10, "gethostbyname2() ignores DNAME, TXT, etc.")
{
  /* Everything below old.test is an alias for the same below new.test. */
  add_record (NAME_AT + 4, ns_t_dname, "\3new\4test", 10);
  int name_at = add_alias ();
  add_address (name_at, 1);
  for (int i = 0; i < 60; i++)
    {
      add_record (name_at, ns_t_txt, "\1x", 2);
    }
  add_address (name_at, 2);
  start_dns ();
  check_host ();
}

/* Let gethostbyname2() read an answer that isn't valid, and remove its
   records. */
static void
check_malformed (void)
{
  CHECK (!gethostbyname2 (NAME, AF_INET) && h_errno == TRY_AGAIN);
  dns.count = dns.size = 0;
}

FIX (malformed, 10, "gethostbyname2() notices malformed answers")
{
  start_dns ();

  /* The name of the first record points to itself. */
  add_address (RECORDS_AT, 1);
  check_malformed ();

  /* The last record is missing, and something else follows. */
  add_address (NAME_AT, 1);
  memset (dns.records + dns.size, 'P', 16);
  dns.size += 16;
  dns.count++;
  check_malformed ();

  /* The message ends after 0 to 15 of the 16 bytes of the last record. */
  for (int missing = 1; missing <= 16; missing++)
    {
      add_address (NAME_AT, 1);
      add_address (NAME_AT, 2);
      dns.size -= missing;
      check_malformed ();
    }

  /* The name is in the record itself, where gethostbyname2() stores something
     else before it copies the name. */
  add_address (RECORDS_AT + 6, 1);
  memcpy (dns.records + 6, "\1x", 3);
  check_malformed ();
}

/* ---- Windows' resolver ---- */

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

FIX (small_buffer, 10, "res_query() doesn't write behind a small buffer")
{
  for (int size = 0; size < 60; size++)
    {
      unsigned char answer[100];
      memset (answer, 0xaa, sizeof answer);
      res_query ("localhost", ns_c_in, ns_t_a, answer, size);
      for (int i = size; i < 100; i++)
	{
	  CHECK (answer[i] == 0xaa);
	}
    }
}

FIX (wrong_section, 10, "res_query() skips a record in the wrong section")
{
  unsigned char answer[512];
  DNS_RECORDA records[3];
  for (int i = 0; i < 3; i++)
    {
      records[i] = (DNS_RECORDA)
	{ .pNext = i < 2 ? &records[i + 1] : NULL, .pName = "c.test",
	  .wType = DNS_TYPE_A, .wDataLength = sizeof (DNS_A_DATA),
	  .Flags.DW = i == 1 ? DnsSectionAddtional : DnsSectionAnswer };
    }
  fake_windows (records);
  CHECK (res_query ("c.test", ns_c_in, ns_t_a, answer, sizeof answer) > 0);
  CHECK (answer[7] == 1 && answer[11] == 1);
}
#endif
