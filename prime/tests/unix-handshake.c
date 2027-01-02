/* unix-handshake.c: what client and server send to each other before connect()
   and accept() return, see unix.h, and what precedes each datagram.  Linux has
   nothing like it. */

#include "unix.h"

#ifdef __CYGWIN__

#include <netinet/in.h>
#include <sys/ioctl.h>
#include <wchar.h>
#include <winternl.h>

/* What each side sends to the other */
struct part
{
  int secret[4];
  struct ucred cred;
};

/* What a socket's file contains, followed by a zero byte */
#define FORMAT "!<socket >%d s %08x-%08x-%08x-%08x"

/* Open a socket's file, which Cygwin refuses to do. */
static HANDLE
open_file (const char *path)
{
  char name[PATH_MAX];
  CHECK (cygwin_conv_path (CCP_POSIX_TO_WIN_A, path, name, sizeof name) == 0);
  HANDLE file = CreateFileA (name, GENERIC_READ | GENERIC_WRITE,
			     FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
			     OPEN_EXISTING, 0, NULL);
  CHECK (file != INVALID_HANDLE_VALUE);
  return file;
}

static void
read_file (const char *path, char *text, int size)
{
  DWORD length;
  HANDLE file = open_file (path);
  CHECK (ReadFile (file, text, size - 1, &length, NULL));
  text[length] = '\0';
  CloseHandle (file);
}

static void
write_file (const char *path, const char *text)
{
  DWORD length;
  HANDLE file = open_file (path);
  CHECK (SetEndOfFile (file));
  CHECK (WriteFile (file, text, strlen (text) + 1, &length, NULL));
  CloseHandle (file);
}

FIX (damaged_file, 20, "connect() fails if the socket's file isn't complete")
{
  char text[400], damaged[400];
  int server = new_server ("server", 0), fd = new_socket (0);
  read_file ("server", text, sizeof text);
  /* If less than the last number is missing, it is just a wrong secret. */
  int length = strlen (text) - 8;
  CHECK (length > 40 && text[length - 1] == '-');
  for (int i = 0; i <= length; i++)
    {
      snprintf (damaged, i + 1, "%s", text);
      write_file ("server", damaged);
      CHECK (connect_to (fd, "server") == -1 && errno == EBADF);
    }
  snprintf (damaged, sizeof damaged, "!<socket >%0300d", 1);
  write_file ("server", damaged);
  CHECK (connect_to (fd, "server") == -1 && errno == EBADF);

  /* There is no port 0. */
  snprintf (damaged, sizeof damaged, FORMAT, 0, 1, 2, 3, 4);
  write_file ("server", damaged);
  CHECK (connect_to (fd, "server") == -1 && errno == EADDRNOTAVAIL);

  /* What follows doesn't matter.  The socket can still be used. */
  snprintf (damaged, sizeof damaged, "%s %0300d", text, 1);
  write_file ("server", damaged);
  CHECK (!readable (server, 0));
  CHECK (are_connected (fd, connect_and_accept (fd, server, "server")));
}

static struct sockaddr_in
local_port (int port)
{
  return (struct sockaddr_in) { .sin_family = AF_INET,
				.sin_port = htons (port),
				.sin_addr.s_addr = htonl (INADDR_LOOPBACK) };
}

/* Connect to the server without a handshake, and get its secret. */
static int
new_tcp_client (const char *path, struct part *part)
{
  char text[200];
  int port, *secret = part->secret, fd = socket (AF_INET, SOCK_STREAM, 0);
  read_file (path, text, sizeof text);
  CHECK (sscanf (text, FORMAT, &port, &secret[0], &secret[1], &secret[2],
		 &secret[3]) == 5);
  part->cred = (struct ucred) { 1234, geteuid (), getegid () };
  struct sockaddr_in name = local_port (port);
  CHECK (connect (fd, (struct sockaddr *) &name, sizeof name) == 0);
  return fd;
}

/* Make a server that does no handshake in accept(), and tell the secret. */
static int
new_tcp_server (const char *path, struct part *part)
{
  char text[200];
  struct sockaddr_in name = local_port (0);
  socklen_t size = sizeof name;
  int fd = socket (AF_INET, SOCK_STREAM, 0);
  CHECK (bind (fd, (struct sockaddr *) &name, size) == 0);
  CHECK (listen (fd, 50) == 0);
  CHECK (getsockname (fd, (struct sockaddr *) &name, &size) == 0);

  *part = (struct part) { { 1, 2, 3, 4 }, { 1234, geteuid (), getegid () } };
  close (new_server (path, 0));
  snprintf (text, sizeof text, FORMAT, ntohs (name.sin_port), 1, 2, 3, 4);
  write_file (path, text);
  return fd;
}

/* Send this in pieces of so many bytes. */
static void
send_pieces (int fd, const void *data, int size, int piece)
{
  for (int sent = 0; sent < size; sent += piece)
    {
      piece = piece < size - sent ? piece : size - sent;
      CHECK (write (fd, (const char *) data + sent, piece) == piece);
      sleep_ms (2);
    }
}

/* Receive the other side's part, and check it. */
static bool
receives (int fd, const struct part *mine, pid_t pid)
{
  struct part other;
  return recv (fd, &other, sizeof other, MSG_WAITALL) == sizeof other
	 && memcmp (other.secret, mine->secret, sizeof other.secret) == 0
	 && other.cred.pid == pid && other.cred.uid == geteuid ()
	 && other.cred.gid == getegid ();
}

/* A part of the handshake, and something that the program sends after it */
struct part_and_data
{
  struct part part;
  char data[5];
};

TEST (client_part, 20, "the client's part can arrive in pieces, or with data")
{
  int server = new_server ("server", 0), all = sizeof (struct part_and_data);
  int pieces[] = { all, sizeof (int[4]), 7, 3 };
  for (int i = 0; i < 4; i++)
    {
      struct part_and_data sent = { .data = "hello" };
      int fd = new_tcp_client ("server", &sent.part);
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  int accepted = accept_one (server);
	  CHECK (reads (accepted, "hello"));
	  CHECK (writes (accepted, "ok"));
	  _exit (0);
	}
      send_pieces (fd, &sent, sizeof (struct part) + 5, pieces[i]);
      CHECK (receives (fd, &sent.part, getpid ()));
      CHECK (reads (fd, "ok") && succeeds (pid));
      close (fd);
    }
}

/* Upstream's client waits for the secret before it sends the credentials. */
FIX (server_part, 20, "the server's part can arrive in pieces, or with data")
{
  struct part_and_data sent = { .data = "hello" };
  int server = new_tcp_server ("server", &sent.part);
  int all = sizeof (struct part_and_data);
  int pieces[] = { all, sizeof (struct part), sizeof (int[4]), 7, 3 };
  for (int i = 0; i < 10; i++)
    {
      bool nonblocking = i & 1;
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  int fd = new_socket (nonblocking ? SOCK_NONBLOCK : 0);
	  begin_connect (fd, "server");
	  CHECK (!nonblocking || end_connect (fd) == 0);
	  CHECK (reads (fd, "hello"));
	  CHECK (writes (fd, "ok"));
	  _exit (0);
	}
      int fd = accept_one (server);
      CHECK (receives (fd, &sent.part, pid));
      send_pieces (fd, &sent, sizeof (struct part) + 5, pieces[i / 2]);
      CHECK (reads (fd, "ok") && succeeds (pid));
      close (fd);
    }
}

FIX (sent_at_once, 20, "a nonblocking connect() sends the client's part")
{
  struct part part;
  int server = new_tcp_server ("server", &part), sent = 0;
  for (int i = 0; i < 20; i++)
    {
      int fd = new_socket (SOCK_NONBLOCK);
      begin_connect (fd, "server");
      int accepted = accept_one (server);
      sent += readable (accepted, 500);
      close (fd);
      close (accepted);
    }
  /* It gives up after 10 ms, which can be too early on a busy machine. */
  CHECK (sent > 10);
}

/* What a wrong server does, and what the client uses */
enum { SENDS_WRONG_SECRET, SENDS_HALF, SENDS_NOTHING, IMPOSTORS };
enum { BLOCKING, NONBLOCKING, CHILD, CLIENTS };

/* Be each kind of server for each kind of client, and make sure that the client
   doesn't send anything of the program. */
static void
run_impostors (void *arg)
{
  int server = *(int *) arg;
  for (int i = 0; i < IMPOSTORS * CLIENTS; i++)
    {
      int kind = i / CLIENTS;
      struct part part;
      char c;
      int fd = accept_one (server);
      CHECK (recv (fd, &part, sizeof part, MSG_WAITALL) == sizeof part);
      part.secret[3]++;
      if (kind != SENDS_NOTHING)
	{
	  int size = kind == SENDS_HALF ? sizeof (int[2]) : sizeof part;
	  CHECK (write (fd, &part, size) == size);
	}
      sleep_ms (100);
      shutdown (fd, SHUT_WR);
      CHECK (read (fd, &c, 1) <= 0);
      close (fd);
    }
}

FIX (impostor, 20, "connect() fails if the server doesn't know the secret")
{
  struct part part;
  int server = new_tcp_server ("server", &part);
  pid_t pid = start_child (run_impostors, &server);
  for (int i = 0; i < IMPOSTORS * CLIENTS; i++)
    {
      int client = i % CLIENTS;
      int fd = new_socket (client == BLOCKING ? 0 : SOCK_NONBLOCK);
      if (client == BLOCKING)
	{
	  CHECK (connect_to (fd, "server") == -1 && errno == ECONNREFUSED);
	}
      else if (client == NONBLOCKING)
	{
	  begin_connect (fd, "server");
	  CHECK (end_connect (fd) == ECONNREFUSED);
	}
      else
	{
	  /* In this process, Winsock doesn't know then that the socket is
	     connected, so shutdown() can't prevent send(). */
	  pid_t child = fork ();
	  CHECK (child >= 0);
	  if (child == 0)
	    {
	      begin_connect (fd, "server");
	      _exit (0);
	    }
	  CHECK (succeeds (child) && writable (fd, 10000));
	}
      CHECK (send (fd, "password", 8, MSG_NOSIGNAL) == -1);
      CHECK (peer_pid (fd) == -1);
      CHECK (connect_to (fd, "server") == -1 && errno == ECONNREFUSED);
      CHECK (send (fd, "password", 8, MSG_NOSIGNAL) == -1);
      close (fd);
    }
  CHECK (succeeds (pid));
}

FIX (stranger, 20, "accept() rejects clients that don't know the secret")
{
  int server = new_server ("server", 0), before = 0;
  for (int i = 0; i < 30; i++)
    {
      struct part part;
      int fd = new_tcp_client ("server", &part);
      if (i == 10)
	{
	  before = count_handles ();
	}
      if (i & 1)
	{
	  part.secret[3]++;
	  CHECK (write (fd, &part, sizeof part) == sizeof part);
	}
      else
	{
	  CHECK (shutdown (fd, SHUT_WR) == 0);
	}
      CHECK (accept (server, NULL, NULL) == -1 && errno == ECONNABORTED);
      close (fd);
    }
  CHECK (count_handles () < before + 10);
  CHECK (reaches ("server", server));
}

NTSTATUS NTAPI NtCreateSemaphore (HANDLE *, ACCESS_MASK, OBJECT_ATTRIBUTES *,
				  LONG, LONG);
NTSTATUS NTAPI NtOpenSemaphore (HANDLE *, ACCESS_MASK, OBJECT_ATTRIBUTES *);

/* Make or open the semaphore that proves who a client is, see
   user_proof_attr ().  Return NULL if that fails. */
static HANDLE
get_proof (int port, int peer_port, bool create, ACCESS_MASK access)
{
  WCHAR key[100], path[200];
  UNICODE_STRING name;
  OBJECT_ATTRIBUTES attributes;
  HANDLE proof;
  NTSTATUS status;
  CHECK (cygwin_internal (CW_GET_INSTKEY, key) == 0);
  swprintf (path, 200, L"\\BaseNamedObjects\\cygwin1S5-%ls\\"
		       L"socket-user.%u.%u", key, ntohs (port),
	    ntohs (peer_port));
  RtlInitUnicodeString (&name, path);
  InitializeObjectAttributes (&attributes, &name, 0, NULL, NULL);
  status = create ? NtCreateSemaphore (&proof, access, &attributes, 0, 1)
		  : NtOpenSemaphore (&proof, access, &attributes);
  return status == 0 ? proof : NULL;
}

/* Accept a client that isn't a program with Cygwin's connect (). */
static int
accept_part (int server, int fd, const struct part *part)
{
  CHECK (write (fd, part, sizeof *part) == sizeof *part);
  return accept_one (server);
}

FIX (claims, 20, "nobody can pretend to be another user")
{
  struct part part;
  struct linger linger = { 1, 0 };
  struct sockaddr_in own, peer;
  socklen_t size = sizeof own;
  int server = new_server ("server", 0);

  /* Windows knows which process has made the socket. */
  int fd = new_tcp_client ("server", &part);
  part.cred.uid = 18;
  part.cred.gid = 544;
  CHECK (peer_pid (accept_part (server, fd, &part)) == getpid ());

  /* With a proof, only the process ID is what the client says. */
  fd = new_tcp_client ("server", &part);
  CHECK (getsockname (fd, (struct sockaddr *) &own, &size) == 0);
  CHECK (getpeername (fd, (struct sockaddr *) &peer, &size) == 0);
  CHECK (get_proof (own.sin_port, peer.sin_port, true, SEMAPHORE_ALL_ACCESS));
  part.cred.uid = 18;
  part.cred.gid = 544;
  int accepted = accept_part (server, fd, &part);
  CHECK (peer_pid (accepted) == 1234);

  /* Somebody else can get the port after a reset, but not use the proof. */
  CHECK (setsockopt (fd, SOL_SOCKET, SO_LINGER, &linger, sizeof linger) == 0);
  CHECK (close (fd) == 0 && readable (accepted, 10000));
  fd = socket (AF_INET, SOCK_STREAM, 0);
  CHECK (bind (fd, (struct sockaddr *) &own, sizeof own) == 0);
  CHECK (connect (fd, (struct sockaddr *) &peer, sizeof peer) == 0);
  CHECK (peer_pid (accept_part (server, fd, &part)) == getpid ());

  fd = new_socket (SOCK_NONBLOCK);
  server = new_tcp_server ("other", &part);
  begin_connect (fd, "other");
  accepted = accept_one (server);
  CHECK (close (server) == 0);
  CHECK (write (accepted, &part, sizeof part) == sizeof part);
  CHECK (end_connect (fd) == 0 && peer_pid (fd) == getpid ());

  /* If a client gives up, nobody can use its proof, or make it unused again. */
  fd = new_socket (SOCK_NONBLOCK);
  server = new_tcp_server ("another", &part);
  begin_connect (fd, "another");
  accepted = accept_one (server);
  CHECK (!readable (fd, 200));
  CHECK (getsockname (accepted, (struct sockaddr *) &own, &size) == 0);
  CHECK (getpeername (accepted, (struct sockaddr *) &peer, &size) == 0);
  HANDLE proof = get_proof (peer.sin_port, own.sin_port, false,
			    SEMAPHORE_MODIFY_STATE);
  CHECK (proof && !get_proof (peer.sin_port, own.sin_port, false, SYNCHRONIZE));
  CHECK (close (fd) == 0);
  CHECK (!ReleaseSemaphore (proof, 1, NULL));
}

/* A datagram socket, one that is connected to it, and a UDP socket that is,
   too, but doesn't know the secret */
static int receiver, sender, stranger;

static void
send_forged (int size)
{
  static char forged[1000];
  CHECK (write (stranger, forged, size) == size);
}

static void
ignore_strangers (void *unused UNUSED)
{
  char data[10];
  int size = -1;
  struct iovec buffer = { data, 3 };
  struct msghdr message = { .msg_iov = &buffer, .msg_iovlen = 1 };

  send_forged (0);
  send_forged (32);
  send_forged (1000);
  CHECK (!readable (receiver, 200));
  send_forged (1000);
  CHECK (recvmsg (receiver, &message, MSG_DONTWAIT) == -1 && errno == EAGAIN);
  send_forged (32);
  CHECK (ioctl (receiver, FIONREAD, &size) == 0 && size == 0);

  send_forged (1000);
  CHECK (writes (sender, "first"));
  send_forged (1000);
  CHECK (writes (sender, "second"));
  send_forged (32);
  CHECK (readable (receiver, 10000));
  CHECK (ioctl (receiver, FIONREAD, &size) == 0 && size == 5);
  CHECK (recvmsg (receiver, &message, MSG_PEEK) == 3);
  CHECK (recvmsg (receiver, &message, 0) == 3);
  CHECK (recvmsg (receiver, &message, 0) == 3 && memcmp (data, "sec", 3) == 0);
  CHECK (!readable (receiver, 0));
}

/* Make the three sockets. */
static void
make_receiver (void)
{
  char text[200];
  int port;
  receiver = socket (AF_UNIX, SOCK_DGRAM, 0);
  sender = socket (AF_UNIX, SOCK_DGRAM, 0);
  stranger = socket (AF_INET, SOCK_DGRAM, 0);
  CHECK (with_path (bind, receiver, "server") == 0);
  CHECK (connect_to (sender, "server") == 0);
  read_file ("server", text, sizeof text);
  CHECK (sscanf (text, "!<socket >%d d", &port) == 1);
  struct sockaddr_in name = local_port (port);
  CHECK (connect (stranger, (struct sockaddr *) &name, sizeof name) == 0);
}

FIX (datagram_strangers, 20, "others can't send to a datagram socket")
{
  make_receiver ();
  CHECK (succeeds (start_child (ignore_strangers, NULL)));
  ignore_strangers (NULL);
}

static void *
send_forged_forever (void *unused UNUSED)
{
  for (;;)
    {
      send_forged (1);
    }
  return NULL;
}

FIX (datagram_flood, 20, "datagrams that don't count don't keep recv() waiting")
{
  char c;
  struct timeval timeout = { 0, 200000 };
  make_receiver ();
  for (int i = 0; i < 2; i++)
    {
      start_thread (send_forged_forever, NULL);
    }
  sleep_ms (100);
  for (int i = 0; i < 5; i++)
    {
      CHECK (!readable (receiver, 0) && !readable (receiver, 100));
      CHECK (recv (receiver, &c, 1, MSG_DONTWAIT) == -1 && errno == EAGAIN);
    }
  CHECK (setsockopt (receiver, SOL_SOCKET, SO_RCVTIMEO, &timeout,
		     sizeof timeout) == 0);
  CHECK (recv (receiver, &c, 1, 0) == -1 && errno == EAGAIN);
}

static void *
accept_fails (void *server)
{
  CHECK (accept (*(int *) server, NULL, NULL) == -1 && errno == ECONNABORTED);
  return NULL;
}

FIX (silent_client, 20, "a client that sends nothing only blocks accept()")
{
  struct part part;
  int server = new_server ("server", 0), other = new_server ("other", 0);
  int fd = new_tcp_client ("server", &part);
  pthread_t thread = start_thread (accept_fails, &server);
  CHECK (!ends (thread, 200));
  /* These need the lock of the descriptor table. */
  close (new_socket (0));
  CHECK (system (":") == 0);
  CHECK (reaches ("other", other));
  CHECK (!ends (thread, 0));
  close (fd);
  CHECK (pthread_join (thread, NULL) == 0);
  CHECK (reaches ("server", server));

  fd = new_tcp_client ("server", &part);
  thread = start_thread (accept_fails, &server);
  CHECK (!ends (thread, 200));
  CHECK (pthread_cancel (thread) == 0 && ends (thread, 10000));
  CHECK (reaches ("server", server));
}

static void *
accept_and_close (void *server)
{
  close (accept_one (*(int *) server));
  return NULL;
}

static void
wait_forever (void *unused UNUSED)
{
  pause ();
}

FIX (new_child, 20, "children that start during accept() don't get the socket")
{
  struct part part;
  int server = new_server ("server", 0);
  int fd = new_tcp_client ("server", &part);
  pthread_t thread = start_thread (accept_and_close, &server);
  CHECK (!ends (thread, 200));
  start_child (wait_forever, NULL);
  CHECK (write (fd, &part, sizeof part) == sizeof part);
  CHECK (receives (fd, &part, getpid ()) && at_eof (fd));
}

/* What all processes that use Cygwin can change: struct wsa_event in
   fhandler.h.  If you change that, change this, too. */
struct shared_state
{
  int serial_number;
  long events;
  int error, owner;
  enum { UNCONNECTED, PENDING, CONNECTED, LISTENER, FAILED_STATE } state;
};

/* Find the state of a socket that waits in connect(), in the shared memory of
   the DLL. */
static struct shared_state *
find_state (int fd)
{
  struct stat st;
  char *dll = (char *) GetModuleHandleA ("cygwin1.dll");
  IMAGE_NT_HEADERS *headers
    = (IMAGE_NT_HEADERS *) (dll + ((IMAGE_DOS_HEADER *) dll)->e_lfanew);
  IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION (headers);
  CHECK (fstat (fd, &st) == 0);
  for (int i = 0; i < headers->FileHeader.NumberOfSections; i++, section++)
    {
      char *p = dll + section->VirtualAddress;
      char *end = p + section->Misc.VirtualSize - sizeof (struct shared_state);
      if (!(section->Characteristics & IMAGE_SCN_MEM_SHARED))
	{
	  continue;
	}
      for (; p <= end; p += 8)
	{
	  struct shared_state *state = (struct shared_state *) p;
	  if (state->serial_number == (int) st.st_ino
	      && state->state == PENDING)
	    {
	      return state;
	    }
	}
    }
  return NULL;
}

/* Upstream doesn't share the state, so this says nothing about it. */
RARE (forged_state, 20, "other users can't make a client trust a wrong server")
{
  struct part part, received;
  char c;
  int states[] = { CONNECTED, FAILED_STATE, UNCONNECTED, LISTENER };
  int server = new_tcp_server ("server", &part);
  for (int i = 0; i < 4; i++)
    {
      struct client client = { new_socket (0), "server", -1 };
      pthread_t thread = start_thread (run_client, &client);
      int fd = accept_one (server);
      CHECK (recv (fd, &received, sizeof received, MSG_WAITALL)
	     == sizeof received);
      CHECK (!ends (thread, 100));
      pid_t pid = fork ();
      CHECK (pid >= 0);
      if (pid == 0)
	{
	  struct shared_state *state = find_state (client.fd);
	  CHECK (state);
	  state->state = states[i];
	  state->events = 0x3f;
	  _exit (0);
	}
      CHECK (succeeds (pid));
      for (int j = 0; j < 3; j++)
	{
	  poll_one (client.fd, POLLIN | POLLOUT, 50);
	  CHECK (send (client.fd, "password", 8, MSG_DONTWAIT | MSG_NOSIGNAL)
		 == -1);
	}
      CHECK (recv (fd, &c, 1, MSG_DONTWAIT) <= 0);
      close (client.fd);
      CHECK (ends (thread, 10000));
      close (fd);
    }
}

#endif
