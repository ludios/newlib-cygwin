/* fhandler_socket_local.cc.

   See fhandler.h for a description of the fhandler classes.

   This file is part of Cygwin.

   This software is a copyrighted work licensed under the terms of the
   Cygwin license.  Please consult the file "CYGWIN_LICENSE" for
   details. */

#define  __INSIDE_CYGWIN_NET__
#define USE_SYS_TYPES_FD_SET

#include "winsup.h"
/* 2014-04-24: Current Mingw headers define sockaddr_in6 using u_long (8 byte)
   because a redefinition for LP64 systems is missing.  This leads to a wrong
   definition and size of sockaddr_in6 when building with winsock headers.
   This definition is also required to use the right u_long type in subsequent
   function calls. */
#undef u_long
#define u_long __ms_u_long
#include "ntsecapi.h"
#include <w32api/ws2tcpip.h>
/* 2025-06-09: win32api headers v13 now define a cmsghdr type which clashes with
   our socket.h. Arrange not to see it here. */
#undef cmsghdr
#define cmsghdr __ms_cmsghdr
#include <w32api/mswsock.h>
#undef cmsghdr
#include <w32api/iphlpapi.h>
#include <unistd.h>
#include <asm/byteorder.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/param.h>
#include <sys/statvfs.h>
#include <cygwin/acl.h>
#include "cygerrno.h"
#include "path.h"
#include "fhandler.h"
#include "dtable.h"
#include "cygheap.h"
#include "pinfo.h"
#include "pwdgrp.h"
#include "shared_info.h"
#include "wininfo.h"
#include "ntdll.h"
#include "tls_pbuf.h"

extern "C" {
  int sscanf (const char *, const char *, ...);
} /* End of "C" section */

#define ASYNC_MASK (FD_READ|FD_WRITE|FD_OOB|FD_ACCEPT|FD_CONNECT)
#define EVENT_MASK (FD_READ|FD_WRITE|FD_OOB|FD_ACCEPT|FD_CONNECT|FD_CLOSE)

static inline mode_t
adjust_socket_file_mode (mode_t mode)
{
  /* Kludge: On Linux, connecting to a socket needs write permission for its
     file, and the read bits mean nothing.  Here, it also needs the contents of
     the file, and who can read them could connect without asking Cygwin.  So
     user/group/other can read it if they can write to it, and only then. */
  const mode_t write_bits = S_IWUSR | S_IWGRP | S_IWOTH;
  return (mode & ~(write_bits << 1)) | ((mode & write_bits) << 1);
}

/* The name that recv_internal () gives to the sender of a datagram, similar to
   that of an abstract socket: "\0d", its port, its secret, and a NUL */
#define SENDER_NAME	"d%04x%08x%08x%08x%08x"
#define SENDER_NAME_LEN	(2 + 4 + 4 * 8 + 1)

/* cygwin internal: map sockaddr into internet domain address */
int
get_inet_addr_local (const struct sockaddr *in, int inlen,
	       struct sockaddr_storage *out, int *outlen,
	       int *type = NULL, int *secret = NULL)
{
  int secret_buf [4];
  int* secret_ptr = (secret ? : secret_buf);

  /* Check for abstract socket. These are generated for AF_LOCAL datagram
     sockets in recv_internal, to allow a datagram server to use sendto
     after recvfrom. */
  const char *name = in->sa_data;
  unsigned port;
  if (inlen >= (int) sizeof (in->sa_family) + SENDER_NAME_LEN
      && name[0] == '\0' && name[SENDER_NAME_LEN - 1] == '\0'
      && sscanf (name + 1, SENDER_NAME, &port, secret_ptr, secret_ptr + 1,
		 secret_ptr + 2, secret_ptr + 3) == 5)
    {
      struct sockaddr_in addr;
      addr.sin_family = AF_INET;
      addr.sin_port = port;
      addr.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
      *outlen = sizeof addr;
      memcpy (out, &addr, *outlen);
      if (type)
	*type = SOCK_DGRAM;
      return 0;
    }

  path_conv pc (in->sa_data, PC_SYM_FOLLOW);
  if (pc.error)
    {
      set_errno (pc.error);
      return SOCKET_ERROR;
    }
  if (!pc.exists ())
    {
      set_errno (ENOENT);
      return SOCKET_ERROR;
    }
  /* Do NOT test for the file being a socket file here.  The socket file
     creation is not an atomic operation, so there is a chance that socket
     files which are just in the process of being created are recognized
     as non-socket files.  To work around this problem we now create the
     file with all sharing disabled.  If the below NtOpenFile fails
     with STATUS_SHARING_VIOLATION we know that the file already exists,
     but the creating process isn't finished yet.  So we yield and try
     again, until we can either open the file successfully, or some error
     other than STATUS_SHARING_VIOLATION occurs.
     Since we now don't know if the file is actually a socket file, we
     perform this check here explicitely. */
  NTSTATUS status;
  HANDLE fh;
  OBJECT_ATTRIBUTES attr;
  IO_STATUS_BLOCK io;

  pc.get_object_attr (attr, sec_none_nih);
  do
    {
      /* As on Linux, sending something to a socket needs write permission. */
      status = NtOpenFile (&fh, GENERIC_READ | FILE_WRITE_DATA | SYNCHRONIZE,
			   &attr, &io, FILE_SHARE_VALID_FLAGS,
			   FILE_SYNCHRONOUS_IO_NONALERT
			   | FILE_OPEN_FOR_BACKUP_INTENT
			   | FILE_NON_DIRECTORY_FILE);
      if (status == STATUS_SHARING_VIOLATION)
	{
	  /* While we hope that the sharing violation is only temporary, we
	     also could easily get stuck here, waiting for a file in use by
	     some greedy Win32 application.  Therefore we should never wait
	     endlessly without checking for signals and thread cancel event. */
	  pthread_testcancel ();
	  if (cygwait (NULL, cw_nowait, cw_sig_eintr) == WAIT_SIGNALED
	      && !_my_tls.call_signal_handler ())
	    {
	      set_errno (EINTR);
	      return SOCKET_ERROR;
	    }
	  yield ();
	}
      else if (!NT_SUCCESS (status))
	{
	  __seterrno_from_nt_status (status);
	  return SOCKET_ERROR;
	}
    }
  while (status == STATUS_SHARING_VIOLATION);
  /* Now test for the SYSTEM bit. */
  FILE_BASIC_INFORMATION fbi;
  status = NtQueryInformationFile (fh, &io, &fbi, sizeof fbi,
				   FileBasicInformation);
  if (!NT_SUCCESS (status))
    {
      NtClose (fh);
      __seterrno_from_nt_status (status);
      return SOCKET_ERROR;
    }
  if (!(fbi.FileAttributes & FILE_ATTRIBUTE_SYSTEM))
    {
      NtClose (fh);
      set_errno (EBADF);
      return SOCKET_ERROR;
    }
  /* Eventually check the content and fetch the required information. */
  char buf[128];
  memset (buf, 0, sizeof buf);
  status = NtReadFile (fh, NULL, NULL, NULL, &io, buf, sizeof buf - 1,
		       NULL, NULL);
  NtClose (fh);
  if (NT_SUCCESS (status))
    {
      struct sockaddr_in sin;
      char ctype;
      sin.sin_family = AF_INET;
      if (strncmp (buf, SOCKET_COOKIE, strlen (SOCKET_COOKIE)))
	{
	  set_errno (EBADF);
	  return SOCKET_ERROR;
	}
      if (sscanf (buf + strlen (SOCKET_COOKIE), "%hu %c %08x-%08x-%08x-%08x",
		  &sin.sin_port,
		  &ctype,
		  secret_ptr, secret_ptr + 1, secret_ptr + 2, secret_ptr + 3)
	  != 6)
	{
	  set_errno (EBADF);
	  return SOCKET_ERROR;
	}
      sin.sin_port = htons (sin.sin_port);
      sin.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
      memcpy (out, &sin, sizeof sin);
      *outlen = sizeof sin;
      if (type)
	*type = (ctype == 's' ? SOCK_STREAM :
		 ctype == 'd' ? SOCK_DGRAM
			      : 0);
      return 0;
    }
  __seterrno_from_nt_status (status);
  return SOCKET_ERROR;
}

/* There's no DLL which exports the symbol WSARecvMsg.  One has to call
   WSAIoctl as below to fetch the function pointer.  Why on earth did the
   MS developers decide not to export a normal symbol for these extension
   functions? */
inline int
get_ext_funcptr (SOCKET sock, void *funcptr)
{
  DWORD bret;
  const GUID guid = WSAID_WSARECVMSG;
  return WSAIoctl (sock, SIO_GET_EXTENSION_FUNCTION_POINTER,
		   (void *) &guid, sizeof (GUID), funcptr, sizeof (void *),
		   &bret, NULL, NULL);
}

fhandler_socket_local::fhandler_socket_local () :
  fhandler_socket_wsock (),
  sun_path (NULL),
  peer_sun_path (NULL),
  status ()
{
}

fhandler_socket_local::~fhandler_socket_local ()
{
  if (sun_path)
    cfree (sun_path);
  if (peer_sun_path)
    cfree (peer_sun_path);
}

/* Make what all descriptors and processes that use the socket share, and the
   secret that others need to connect to it, or to send a datagram to it. */
bool
fhandler_socket_local::init_handshake ()
{
  handshake_hdl = CreateFileMappingW (INVALID_HANDLE_VALUE, &sec_none,
				      PAGE_READWRITE, 0, sizeof *handshake,
				      NULL);
  if (!handshake_hdl || !map_handshake ()
      || !RtlGenRandom (connect_secret, sizeof connect_secret))
    {
      __seterrno ();
      return false;
    }
  return true;
}

int
fhandler_socket_local::socket (int af, int type, int protocol, int flags)
{
  SOCKET sock;
  int ret;

  if (type != SOCK_STREAM && type != SOCK_DGRAM)
    {
      set_errno (EINVAL);
      return -1;
    }
  if (protocol != 0)
    {
      set_errno (EPROTONOSUPPORT);
      return -1;
    }
  if (!init_handshake ())
    goto err;
  sock = ::socket (AF_INET, type, protocol);
  if (sock == INVALID_SOCKET)
    {
      set_winsock_errno ();
      goto err;
    }
  ret = set_socket_handle (sock, af, type, flags);
  if (ret == 0)
    return 0;
  ::closesocket (sock);
err:
  if (handshake_hdl)
    NtClose (handshake_hdl);
  handshake_hdl = NULL;
  return -1;
}

int
fhandler_socket_local::socketpair (int af, int type, int protocol, int flags,
				   fhandler_socket *_fh_out)
{
  SOCKET insock = INVALID_SOCKET;
  SOCKET outsock = INVALID_SOCKET;
  SOCKET sock = INVALID_SOCKET;
  struct sockaddr_in sock_in, sock_out;
  int len;
  fhandler_socket_local *fh_out = reinterpret_cast<fhandler_socket_local *>
				  (_fh_out);

  if (type != SOCK_STREAM && type != SOCK_DGRAM)
        {
          set_errno (EINVAL);
          return -1;
        }
  if (protocol != 0)
    {
      set_errno (EPROTONOSUPPORT);
      return -1;
    }
  /* create listening socket */
  sock = ::socket (AF_INET, type, 0);
  if (sock == INVALID_SOCKET)
    {
      set_winsock_errno ();
      goto err;
    }
  /* bind to unused port */
  sock_in.sin_family = AF_INET;
  sock_in.sin_port = 0;
  sock_in.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  if (::bind (sock, (struct sockaddr *) &sock_in, sizeof (sock_in)) < 0)
    {
      set_winsock_errno ();
      goto err;
    }
  /* fetch socket name */
  len = sizeof (sock_in);
  if (::getsockname (sock, (struct sockaddr *) &sock_in, &len) < 0)
    {
      set_winsock_errno ();
      goto err;
    }
  /* on stream sockets, create listener */
  if (type == SOCK_STREAM && ::listen (sock, SOMAXCONN) < 0)
    {
      set_winsock_errno ();
      goto err;
    }
  /* create connecting socket */
  outsock = ::socket (AF_INET, type, 0);
  if (outsock == INVALID_SOCKET)
    {
      set_winsock_errno ();
      goto err;
    }
  /* on datagram sockets, bind connecting socket */
  if (type == SOCK_DGRAM)
    {
      sock_out.sin_family = AF_INET;
      sock_out.sin_port = 0;
      sock_out.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
      if (::bind (outsock, (struct sockaddr *) &sock_out,
		  sizeof (sock_out)) < 0)
	{
	  set_winsock_errno ();
	  goto err;
	}
      /* ...and fetch name */
      len = sizeof (sock_out);
      if (::getsockname (outsock, (struct sockaddr *) &sock_out, &len) < 0)
	{
	  set_winsock_errno ();
	  goto err;
	}
    }
  sock_in.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  if (type == SOCK_DGRAM)
    sock_out.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  /* connect */
  if (::connect (outsock, (struct sockaddr *) &sock_in, sizeof (sock_in)) < 0)
    {
      set_winsock_errno ();
      goto err;
    }
  if (type == SOCK_STREAM)
    {
      /* On stream sockets, accept the connection and close the listener.  Any
	 process can connect to its port, maybe before outsock did.  So go on
	 until the other side is outsock. */
      len = sizeof (sock_out);
      if (::getsockname (outsock, (struct sockaddr *) &sock_out, &len) < 0)
	{
	  set_winsock_errno ();
	  goto err;
	}
      do
	{
	  if (insock != INVALID_SOCKET)
	    ::closesocket (insock);
	  len = sizeof (sock_in);
	  insock = ::accept (sock, (struct sockaddr *) &sock_in, &len);
	  if (insock == INVALID_SOCKET)
	    {
	      set_winsock_errno ();
	      goto err;
	    }
	}
      while (sock_in.sin_port != sock_out.sin_port
	     || sock_in.sin_addr.s_addr != sock_out.sin_addr.s_addr);
      ::closesocket (sock);
    }
  else
    {
      /* on datagram sockets, connect vice versa */
      if (::connect (sock, (struct sockaddr *) &sock_out,
		   sizeof (sock_out)) < 0)
	{
	  set_winsock_errno ();
	  goto err;
	}
      insock = sock;
    }
  sock = INVALID_SOCKET;

  /* postprocessing */
  if (af == AF_LOCAL && type == SOCK_STREAM)
    {
      af_local_set_sockpair_cred ();
      fh_out->af_local_set_sockpair_cred ();
    }
  else
    {
      if (!init_handshake () || !fh_out->init_handshake ())
	goto err;
      memcpy (handshake->server.secret, fh_out->connect_secret,
	      sizeof connect_secret);
      memcpy (fh_out->handshake->server.secret, connect_secret,
	      sizeof connect_secret);
    }
  if (set_socket_handle (insock, af, type, flags) < 0
      || fh_out->set_socket_handle (outsock, af, type, flags) < 0)
    goto err;
  connect_state (connected);
  fh_out->connect_state (connected);

  return 0;

err:
  if (sock != INVALID_SOCKET)
    ::closesocket (sock);
  if (insock != INVALID_SOCKET)
    ::closesocket (insock);
  if (outsock != INVALID_SOCKET)
    ::closesocket (outsock);
  if (handshake_hdl)
    NtClose (handshake_hdl);
  if (fh_out->handshake_hdl)
    NtClose (fh_out->handshake_hdl);
  handshake_hdl = fh_out->handshake_hdl = NULL;
  return -1;
}

void
fhandler_socket_local::af_local_set_sockpair_cred ()
{
  sec_pid = sec_peer_pid = getpid ();
  sec_uid = geteuid ();
  sec_gid = sec_peer_gid = getegid ();
  RtlCopySid (sizeof sec_peer_sid, sec_peer_sid, cygheap->user.sid ());
}

/* Both sides of a stream socket tell each other who they are, but a program
   could send anything.  So the other side only believes that if it also finds
   a semaphore with the numbers of both ports in its name, and then looks who
   owns that.  The kernel lets nobody but an administrator make an object that
   belongs to another user.  The ports are in network byte order.  For a
   listening socket, PEER_PORT is 0.

   Once a client's connection was reset, others can use its port, even if it
   still has the socket.  So its semaphore is only good for one connection: who
   looks at it releases it, which only works once, as others can't wait for it.
   The client closes it at the end of the handshake. */
static POBJECT_ATTRIBUTES
user_proof_attr (POBJECT_ATTRIBUTES attr, PUNICODE_STRING uname, PWCHAR name,
		 USHORT port, USHORT peer_port, PSECURITY_DESCRIPTOR sd)
{
  __small_swprintf (name, L"socket-user.%u.%u", ntohs (port),
		    ntohs (peer_port));
  RtlInitUnicodeString (uname, name);
  InitializeObjectAttributes (attr, uname, sd ? OBJ_INHERIT : 0,
			      get_shared_parent_dir (), sd);
  return attr;
}

/* Make that semaphore.  This fails if somebody else already has one with this
   name, to pretend that the socket is his.  Then send 0 as the process ID, so
   that the other side doesn't believe it. */
bool
fhandler_socket_local::prove_user (USHORT port, USHORT peer_port)
{
  WCHAR name[32];
  UNICODE_STRING uname;
  OBJECT_ATTRIBUTES attr;
  PSECURITY_DESCRIPTOR sd = everyone_sd (READ_CONTROL | SEMAPHORE_MODIFY_STATE);
  NTSTATUS status;

  RtlSetOwnerSecurityDescriptor (sd, cygheap->user.sid (), FALSE);
  status = NtCreateSemaphore (&user_proof,
			      READ_CONTROL | SEMAPHORE_MODIFY_STATE,
			      user_proof_attr (&attr, &uname, name, port,
					       peer_port, sd), 0, 1);
  if (!NT_SUCCESS (status))
    {
      debug_printf ("NtCreateSemaphore(%S), %y", &uname, status);
      user_proof = NULL;
      return false;
    }
  if (close_on_exec ())
    set_no_inheritance (user_proof, true);
  return true;
}

/* Get the owner of the semaphore that the other side has made, which calls the
   ports PORT and PEER_PORT.  SID gets zeros if there is none, or if it's
   used. */
static void
find_user (USHORT port, USHORT peer_port, BYTE (&sid)[SECURITY_MAX_SID_SIZE])
{
  WCHAR name[32];
  UNICODE_STRING uname;
  OBJECT_ATTRIBUTES attr;
  NTSTATUS status;
  HANDLE h;
  BYTE sd[SD_MIN_SIZE + SECURITY_MAX_SID_SIZE] __attribute__ ((aligned (8)));
  PSID owner;
  BOOLEAN dummy;
  ULONG len;

  memset (sid, 0, sizeof sid);
  status = NtOpenSemaphore (&h, peer_port
				? READ_CONTROL | SEMAPHORE_MODIFY_STATE
				: READ_CONTROL,
			    user_proof_attr (&attr, &uname, name, port,
					     peer_port, NULL));
  if (!NT_SUCCESS (status))
    {
      debug_printf ("NtOpenSemaphore(%S), %y", &uname, status);
      return;
    }
  if ((!peer_port || ReleaseSemaphore (h, 1, NULL))
      && NT_SUCCESS (NtQuerySecurityObject (h, OWNER_SECURITY_INFORMATION, sd,
					    sizeof sd, &len))
      && NT_SUCCESS (RtlGetOwnerSecurityDescriptor (sd, &owner, &dummy))
      && owner)
    RtlCopySid (sizeof sid, sid, owner);
  NtClose (h);
}

/* Programs with another DLL and native ones have no such event.  But Windows
   knows which process has made the socket with these ports, and when.  If that
   is one of our own user, let PID and SID tell that, otherwise clear them.  PID
   is what the other side has sent, and gets -1 if it's no Cygwin process.

   Another process might use the socket by now.  But only services give theirs
   to other users, e.g. sshd, and run as SYSTEM.  So don't believe that the
   other side is SYSTEM.  If the process is younger than the socket, it just has
   the same ID as one that has ended.  We can't know whether the process only
   passes on what others send, as ssh -D does. */
static void
find_process (USHORT port, USHORT peer_port, pid_t &pid,
	      BYTE (&sid)[SECURITY_MAX_SID_SIZE])
{
  PMIB_TCPTABLE_OWNER_MODULE tab = NULL;
  /* A signal handler may have interrupted the program's own malloc. */
  HANDLE heap = GetProcessHeap ();
  DWORD size = 0, ret;
  const DWORD addr = htonl (INADDR_LOOPBACK);

  if (pid && sid[0])
    return;
  pid = 0;
  memset (sid, 0, sizeof sid);
  if (cygheap->user.sid () == well_known_system_sid)
    return;
  while ((ret = GetExtendedTcpTable (tab, &size, FALSE, AF_INET,
				     TCP_TABLE_OWNER_MODULE_ALL, 0))
	 == ERROR_INSUFFICIENT_BUFFER)
    {
      if (tab)
	HeapFree (heap, 0, tab);
      size += 20 * sizeof *tab->table;	/* There might be more by then. */
      tab = (PMIB_TCPTABLE_OWNER_MODULE) HeapAlloc (heap, 0, size);
      if (!tab)
	return;
    }
  for (DWORD i = 0; ret == NO_ERROR && i < tab->dwNumEntries; ++i)
    {
      PMIB_TCPROW_OWNER_MODULE row = &tab->table[i];
      KERNEL_USER_TIMES times;
      cygsid user (NO_SID);
      HANDLE proc, tok;

      if (row->dwLocalAddr != addr || (USHORT) row->dwLocalPort != port
	  || (peer_port ? row->dwRemoteAddr != addr
			  || (USHORT) row->dwRemotePort != peer_port
			: row->dwState != MIB_TCP_STATE_LISTEN))
	continue;
      proc = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE,
			  row->dwOwningPid);
      if (!proc)
	break;
      if (NT_SUCCESS (NtQueryInformationProcess (proc, ProcessTimes, &times,
						 sizeof times, NULL))
	  && times.CreateTime.QuadPart < row->liCreateTimestamp.QuadPart
	  && NT_SUCCESS (NtOpenProcessToken (proc, TOKEN_QUERY, &tok)))
	{
	  if (NT_SUCCESS (NtQueryInformationToken (tok, TokenUser, &user,
						   sizeof user, &size))
	      && user == cygheap->user.sid ())
	    {
	      pid = cygwin_pid (row->dwOwningPid) ?: -1;
	      RtlCopySid (sizeof sid, sid, user);
	    }
	  NtClose (tok);
	}
      CloseHandle (proc);
      break;
    }
  if (tab)
    HeapFree (heap, 0, tab);
}

void
fhandler_socket_local::af_local_setblocking (bool &async, bool &nonblocking)
{
  async = async_io ();
  nonblocking = is_nonblocking ();
  if (async)
    {
      WSAAsyncSelect (get_socket (), winmsg, 0, 0);
      WSAEventSelect (get_socket (), wsock_evt, EVENT_MASK);
    }
  set_nonblocking (false);
  async_io (false);
}

void
fhandler_socket_local::af_local_unsetblocking (bool async, bool nonblocking)
{
  if (nonblocking)
    set_nonblocking (true);
  if (async)
    {
      WSAAsyncSelect (get_socket (), winmsg, WM_ASYNCIO, ASYNC_MASK);
      async_io (true);
    }
}

bool
fhandler_socket_local::af_local_recv_secret ()
{
  int out[4] = { 0, 0, 0, 0 };
  int rest = sizeof out;
  char *ptr = (char *) out;
  while (rest > 0)
    {
      int ret = recvfrom (ptr, rest, 0, NULL, NULL);
      if (ret <= 0)
	break;
      rest -= ret;
      ptr += ret;
    }
  if (rest == 0)
    {
      debug_printf ("Received af_local secret: %08x-%08x-%08x-%08x",
		    out[0], out[1], out[2], out[3]);
      if (out[0] != connect_secret[0] || out[1] != connect_secret[1]
	  || out[2] != connect_secret[2] || out[3] != connect_secret[3])
	{
	  debug_printf ("Receiving af_local secret mismatch");
	  return false;
	}
    }
  else
    debug_printf ("Receiving af_local secret failed");
  return rest == 0;
}

bool
fhandler_socket_local::af_local_send_secret ()
{
  int rest = sizeof connect_secret;
  char *ptr = (char *) connect_secret;
  while (rest > 0)
    {
      int ret = sendto (ptr, rest, 0, NULL, 0);
      if (ret <= 0)
	break;
      rest -= ret;
      ptr += ret;
    }
  debug_printf ("Sending af_local secret %s", rest == 0 ? "succeeded"
							: "failed");
  return rest == 0;
}

bool
fhandler_socket_local::af_local_recv_cred ()
{
  struct ucred out = { (pid_t) 0, (uid_t) -1, (gid_t) -1 };
  int rest = sizeof out;
  char *ptr = (char *) &out;
  while (rest > 0)
    {
      int ret = recvfrom (ptr, rest, 0, NULL, NULL);
      if (ret <= 0)
	break;
      rest -= ret;
      ptr += ret;
    }
  if (rest == 0)
    {
      debug_printf ("Received eid credentials: pid: %d, uid: %d, gid: %d",
		    out.pid, out.uid, out.gid);
      sec_peer_gid = out.gid;
      /* The client waits for our credentials, so its semaphore still exists.
	 Only look at 127.0.0.1, because others can use the same port with
	 127.0.0.2. */
      struct sockaddr_in own, peer;
      int own_len = sizeof own, peer_len = sizeof peer;
      if (!::getsockname (get_socket (), (struct sockaddr *) &own, &own_len)
	  && !::getpeername (get_socket (), (struct sockaddr *) &peer,
			     &peer_len)
	  && peer.sin_addr.s_addr == htonl (INADDR_LOOPBACK))
	{
	  find_user (peer.sin_port, own.sin_port, sec_peer_sid);
	  find_process (peer.sin_port, own.sin_port, out.pid, sec_peer_sid);
	}
      sec_peer_pid = out.pid;
    }
  else
    debug_printf ("Receiving eid credentials failed");
  return rest == 0;
}

bool
fhandler_socket_local::af_local_send_cred ()
{
  struct ucred in = { sec_pid, sec_uid, sec_gid };
  int rest = sizeof in;
  char *ptr = (char *) &in;
  while (rest > 0)
    {
      int ret = sendto (ptr, rest, 0, NULL, 0);
      if (ret <= 0)
	break;
      rest -= ret;
      ptr += ret;
    }
  if (rest == 0)
    debug_printf ("Sending eid credentials succeeded");
  else
    debug_printf ("Sending eid credentials failed");
  return rest == 0;
}

/* Go on with the client's side of the handshake, as far as that's possible
   without waiting for the server, which does its part in accept ().  Return 0
   if the server knows the secret, 1 if this isn't finished yet, or -1 if it
   failed.  evaluate_events () calls this if handshake_pending (), and holds
   wsock_mtx.  Each time, it can be another process. */
int
fhandler_socket_local::af_local_connect ()
{
  WSABUF buf;
  DWORD len, flags = 0;
  unsigned received;

  if (handshake->state == handshake_connecting)
    return 1;

  /* See start_connect ().  This might not be the process that called it. */
  u_long nonblocking = 1;
  ::ioctlsocket (get_socket (), FIONBIO, &nonblocking);

  /* After it has got our part, the server might stop listening. */
  if (handshake->state == handshake_connected)
    find_user (handshake->server_port, 0, handshake->server_sid);
  /* If the process that has sent our part ends before the server calls
     accept (), this one has to prove who we are. */
  if (!user_proof && handshake->client_port
      && handshake->client.cred.uid == geteuid ())
    prove_user (handshake->client_port, handshake->server_port);

  if (handshake->state == handshake_connected)
    {
      if (!user_proof)
	handshake->client.cred.pid = 0;
      /* If this process is killed meanwhile, nobody must send it again. */
      handshake->state = handshake_sent;
      buf = { sizeof handshake->client, (char *) &handshake->client };
      /* Nothing has been sent yet, so there is enough space for it. */
      if (::WSASendTo (get_socket (), &buf, 1, &len, 0, NULL, 0, NULL, NULL)
	  || len != sizeof handshake->client)
	{
	  if (WSAGetLastError () != WSAENOTSOCK)
	    goto refused;
	  /* Another thread has closed this descriptor, but not the others. */
	  handshake->state = handshake_connected;
	  return 1;
	}
      debug_printf ("Sent af_local secret and credentials");
    }
  /* A child process might change handshake->received. */
  while ((received = handshake->received) < sizeof handshake->server)
    {
      buf = { (ULONG) sizeof handshake->server - received,
	      (char *) &handshake->server + received };
      if (::WSARecv (get_socket (), &buf, 1, &len, &flags, NULL, NULL))
	{
	  if (WSAGetLastError () == WSAEWOULDBLOCK
	      || WSAGetLastError () == WSAENOTSOCK)
	    return 1;
	  goto refused;
	}
      if (!len)
	goto refused;
      handshake->received = received + len;
    }
  if (!memcmp (handshake->server.secret, handshake->client.secret,
	       sizeof handshake->client.secret))
    {
      debug_printf ("Received eid credentials: pid: %d, uid: %d, gid: %d",
		    handshake->server.cred.pid, handshake->server.cred.uid,
		    handshake->server.cred.gid);
      /* The server might not listen anymore. */
      find_process (handshake->server_port, handshake->client_port,
		    handshake->server.cred.pid, handshake->server_sid);
      af_local_copy_server ();
      handshake->state = handshake_done;
      drop_user_proof (true);
      return 0;
    }

refused:
  debug_printf ("Handshake with the server failed");
  ::shutdown (get_socket (), SD_BOTH);
  handshake->state = handshake_refused;
  drop_user_proof (true);
  WSASetLastError (WSAECONNREFUSED);
  return -1;
}

void
fhandler_socket_local::af_local_copy_server ()
{
  sec_peer_pid = handshake->server.cred.pid;
  sec_peer_gid = handshake->server.cred.gid;
  memcpy (sec_peer_sid, handshake->server_sid, sizeof sec_peer_sid);
}

int
fhandler_socket_local::af_local_accept ()
{
  bool orig_async_io, orig_is_nonblocking;

  debug_printf ("af_local_accept called, no_getpeereid=%d", no_getpeereid ());
  if (no_getpeereid ())
    return 0;

  af_local_setblocking (orig_async_io, orig_is_nonblocking);
  if (!af_local_recv_secret () || !af_local_send_secret ()
      || !af_local_recv_cred () || !af_local_send_cred ())
    {
      debug_printf ("connect from unauthorized client");
      ::shutdown (get_socket (), SD_BOTH);
      WSASetLastError (WSAECONNABORTED);
      return -1;
    }
  af_local_unsetblocking (orig_async_io, orig_is_nonblocking);
  return 0;
}

int
fhandler_socket_local::af_local_set_no_getpeereid ()
{
  if (get_addr_family () != AF_LOCAL || get_socket_type () != SOCK_STREAM)
    {
      set_errno (EINVAL);
      return -1;
    }
  if (connect_state () != unconnected)
    {
      set_errno (EALREADY);
      return -1;
    }

  debug_printf ("no_getpeereid set");
  no_getpeereid (true);
  return 0;
}

void
fhandler_socket_local::af_local_set_cred ()
{
  sec_pid = getpid ();
  sec_uid = geteuid ();
  sec_gid = getegid ();
  sec_peer_pid = (pid_t) 0;
  if (!user_proof)
    sec_pid = 0;
}

void
fhandler_socket_local::af_local_copy (fhandler_socket_local *sock)
{
  sock->connect_secret[0] = connect_secret[0];
  sock->connect_secret[1] = connect_secret[1];
  sock->connect_secret[2] = connect_secret[2];
  sock->connect_secret[3] = connect_secret[3];
  sock->sec_pid = sec_pid;
  sock->sec_uid = sec_uid;
  sock->sec_gid = sec_gid;
  sock->sec_peer_pid = sec_peer_pid;
  sock->no_getpeereid (no_getpeereid ());
}

/* Call WSARecv () like recv (). */
static int
wsock_recv (SOCKET sock, void *ptr, ULONG len, DWORD flags)
{
  WSABUF buf = { len, (char *) ptr };
  DWORD ret;

  return WSARecv (sock, &buf, 1, &ret, &flags, NULL, NULL) ? SOCKET_ERROR
							    : (int) ret;
}

/* Is there a datagram for recv ()?  Throw away those that don't contain our
   secret.  If another thread receives at the same time, this can be the wrong
   one, but who sends such datagrams can also fill the buffer, so that others
   get lost. */
bool
fhandler_socket_local::af_local_datagram ()
{
  if (get_socket_type () != SOCK_DGRAM)
    return true;
  for (int i = 0; i < 1000; i++)
    {
      datagram_header header;
      int ret = wsock_recv (get_socket (), &header, sizeof header, MSG_PEEK);

      /* Let recv () return any other error. */
      if (ret < 0 && WSAGetLastError () != WSAEMSGSIZE)
	return WSAGetLastError () != WSAEWOULDBLOCK;
      if ((ret < 0 || ret == sizeof header)
	  && !memcmp (header.receiver, connect_secret, sizeof connect_secret))
	return true;
      wsock_recv (get_socket (), &header, sizeof header, 0);
    }
  /* Somebody sends them all the time.  Let the caller look at the clock.  If
     there are more, Winsock sets FD_READ again. */
  return false;
}

int
fhandler_socket_local::dup (fhandler_base *child, int flags)
{
  if (get_flags () & O_PATH)
    /* We're viewing the socket as a disk file, but fhandler_base::dup
       suffices here. */
    return fhandler_base::dup (child, flags);

  fhandler_socket_local *fhs = (fhandler_socket_local *) child;
  fhs->set_sun_path (get_sun_path ());
  fhs->set_peer_sun_path (get_peer_sun_path ());
  return fhandler_socket_wsock::dup (child, flags);
}

int
fhandler_socket_local::open (int flags, mode_t mode)
{
  /* We don't support opening sockets unless O_PATH is specified. */
  if (flags & O_PATH)
    return open_fs (flags, mode);

  set_errno (EOPNOTSUPP);
  return 0;
}

int
fhandler_socket_local::close (int flag)
{
  if (get_flags () & O_PATH)
    return fhandler_base::close ();
  else
    return fhandler_socket_wsock::close ();	/* SO_LINGER has no effect. */
}

int
fhandler_socket_local::fcntl (int cmd, intptr_t arg)
{
  if (get_flags () & O_PATH)
    /* We're viewing the socket as a disk file, but
       fhandler_base::fcntl suffices here. */
    return fhandler_base::fcntl (cmd, arg);
  else
    return fhandler_socket_wsock::fcntl (cmd, arg);
}

int
fhandler_socket_local::ioctl (unsigned int cmd, void *p)
{
  if (get_socket_type () != SOCK_DGRAM
      || (cmd != FIONREAD && cmd != _IOR('f', 127, u_long)))
    return fhandler_socket_wsock::ioctl (cmd, p);

  /* Winsock adds up the sizes of all datagrams, including the headers.  As on
     Linux, return that of the next one. */
  tmp_pathbuf tp;
  int ret = af_local_datagram ()
	    ? wsock_recv (get_socket (), tp.w_get (),
			  NT_MAX_PATH * sizeof (WCHAR), MSG_PEEK)
	    : (int) sizeof (datagram_header);
  if (ret < 0)
    switch (WSAGetLastError ())
      {
      case WSAEINVAL:		/* It has no name yet. */
      case WSAESHUTDOWN:
      case WSAEWOULDBLOCK:	/* Another thread was faster. */
	ret = sizeof (datagram_header);
	break;
      default:
	set_winsock_errno ();
	return -1;
      }
  __try
    {
      *(int *) p = ret - sizeof (datagram_header);
      return 0;
    }
  __except (EFAULT) {}
  __endtry
  return -1;
}

int
fhandler_socket_local::fstat (struct stat *buf)
{
  if (!dev ().isfs ())
    /* fstat called on a socket. */
    return fhandler_socket_wsock::fstat (buf);

  /* stat/lstat on a socket file or fstat on a socket opened w/ O_PATH. */
  int res = fhandler_base::fstat_fs (buf);
  if (!res)
    {
      buf->st_mode = (buf->st_mode & ~S_IFMT) | S_IFSOCK;
      buf->st_size = 0;
    }
  return res;
}

int
fhandler_socket_local::fstatvfs (struct statvfs *sfs)
{
  if (!dev ().isfs ())
    /* fstatvfs called on a socket. */
    return fhandler_socket_wsock::fstatvfs (sfs);

  /* statvfs on a socket file or fstatvfs on a socket opened w/ O_PATH. */
  if (get_flags () & O_PATH)
    /* We already have a handle. */
    {
      HANDLE h = get_handle ();
      if (h)
	return fstatvfs_by_handle (h, sfs);
    }
  fhandler_disk_file fh (pc);
  fh.get_device () = FH_FS;
  return fh.fstatvfs (sfs);
}

int
fhandler_socket_local::fchmod (mode_t newmode)
{
  if (!dev ().isfs ())
    /* fchmod called on a socket. */
    return fhandler_socket_wsock::fchmod (newmode);

  /* chmod on a socket file.  [We won't get here if fchmod is called
     on a socket opened w/ O_PATH.] */
  fhandler_disk_file fh (pc);
  fh.get_device () = FH_FS;
  return fh.fchmod (S_IFSOCK | adjust_socket_file_mode (newmode));
}

int
fhandler_socket_local::fchown (uid_t uid, gid_t gid)
{
  if (!dev ().isfs ())
    /* fchown called on a socket. */
    return fhandler_socket_wsock::fchown (uid, gid);

  /* chown/lchown on a socket file.  [We won't get here if fchown is
     called on a socket opened w/ O_PATH.] */
  fhandler_disk_file fh (pc);
  return fh.fchown (uid, gid);
}

int
fhandler_socket_local::facl (int cmd, int nentries, aclent_t *aclbufp)
{
  if (!dev ().isfs ())
    /* facl called on a socket. */
    return fhandler_socket_wsock::facl (cmd, nentries, aclbufp);

  /* facl on a socket file.  [We won't get here if facl is called on a
     socket opened w/ O_PATH.] */
  fhandler_disk_file fh (pc);
  return fh.facl (cmd, nentries, aclbufp);
}

int
fhandler_socket_local::link (const char *newpath)
{
  if (!dev ().isfs ())
    /* linkat w/ AT_EMPTY_PATH called on a socket not opened w/ O_PATH. */
    return fhandler_socket_wsock::link (newpath);
  /* link on a socket file or linkat w/ AT_EMPTY_PATH called on a
     socket opened w/ O_PATH. */
  fhandler_disk_file fh (pc);
  if (get_flags () & O_PATH)
    fh.set_handle (get_handle ());
  return fh.link (newpath);
}

int
fhandler_socket_local::bind (const struct sockaddr *name, int namelen)
{
  int res = -1;

#define un_addr ((struct sockaddr_un *) name)
  struct sockaddr_in sin;
  int len = namelen - offsetof (struct sockaddr_un, sun_path);

  /* Check that name is within bounds.  Don't check if the string is
     NUL-terminated, because there are projects out there which set
     namelen to a value which doesn't cover the trailing NUL. */
  if (len <= 1 || (len = strnlen (un_addr->sun_path, len)) > UNIX_PATH_MAX)
    {
      set_errno (len <= 1 ? (len == 1 ? ENOENT : EINVAL) : ENAMETOOLONG);
      return -1;
    }
  /* Copy over the sun_path string into a buffer big enough to add a
     trailing NUL. */
  char sun_path[len + 1];
  strncpy (sun_path, un_addr->sun_path, len);
  sun_path[len] = '\0';

  /* This isn't entirely foolproof, but we check first if the file exists
     so we can return with EADDRINUSE before having bound the socket.
     This allows an application to call bind again on the same socket using
     another filename.  If we bind first, the application will not be able
     to call bind successfully ever again.  Don't follow a symbolic link, even
     if its target doesn't exist.  Somebody else might have put it there. */
  path_conv pc (sun_path, PC_SYM_NOFOLLOW);
  if (pc.error)
    {
      set_errno (pc.error);
      return -1;
    }
  if (pc.exists ())
    {
      set_errno (EADDRINUSE);
      return -1;
    }

  sin.sin_family = AF_INET;
  sin.sin_port = 0;
  sin.sin_addr.s_addr = htonl (INADDR_LOOPBACK);
  if (::bind (get_socket (), (sockaddr *) &sin, len = sizeof sin))
    {
      syscall_printf ("AF_LOCAL: bind failed");
      set_winsock_errno ();
      return -1;
    }
  if (::getsockname (get_socket (), (sockaddr *) &sin, &len))
    {
      syscall_printf ("AF_LOCAL: getsockname failed");
      set_winsock_errno ();
      return -1;
    }

  sin.sin_port = ntohs (sin.sin_port);
  debug_printf ("AF_LOCAL: socket bound to port %u", sin.sin_port);

  mode_t mode = S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH;
  DWORD fattr = FILE_ATTRIBUTE_SYSTEM;
  if (!pc.has_acls ()
      && !(mode & ~cygheap->umask & (S_IWUSR | S_IWGRP | S_IWOTH)))
    fattr |= FILE_ATTRIBUTE_READONLY;
  SECURITY_ATTRIBUTES sa = sec_none_nih;
  NTSTATUS status;
  HANDLE fh;
  OBJECT_ATTRIBUTES attr;
  IO_STATUS_BLOCK io;
  ULONG access = DELETE | FILE_GENERIC_WRITE;

  /* If the filesystem supports ACLs, we will overwrite the DACL after the
     call to NtCreateFile.  This requires a handle with READ_CONTROL and
     WRITE_DAC access, otherwise get_file_sd and set_file_sd both have to
     open the file again.
     FIXME: On remote NTFS shares open sometimes fails because even the
     creator of the file doesn't have the right to change the DACL.
     I don't know what setting that is or how to recognize such a share,
     so for now we don't request WRITE_DAC on remote drives. */
  if (pc.has_acls () && !pc.isremote ())
    access |= READ_CONTROL | WRITE_DAC | WRITE_OWNER;

  status = NtCreateFile (&fh, access, pc.get_object_attr (attr, sa), &io,
			 NULL, fattr, 0, FILE_CREATE,
			 FILE_NON_DIRECTORY_FILE
			 | FILE_SYNCHRONOUS_IO_NONALERT
			 | FILE_OPEN_FOR_BACKUP_INTENT
			 | FILE_OPEN_REPARSE_POINT,
			 NULL, 0);
  if (!NT_SUCCESS (status))
    {
      if (io.Information == FILE_EXISTS)
	set_errno (EADDRINUSE);
      else
	__seterrno_from_nt_status (status);
    }
  else
    {
      if (pc.has_acls ())
	set_created_file_access (fh, pc, S_IFSOCK | mode);
      char buf[sizeof (SOCKET_COOKIE) + 80];
      __small_sprintf (buf, "%s%u %c %08x-%08x-%08x-%08x", SOCKET_COOKIE,
		       sin.sin_port,
		       get_socket_type () == SOCK_STREAM ? 's'
		       : get_socket_type () == SOCK_DGRAM ? 'd' : '-',
		       connect_secret[0], connect_secret[1],
		       connect_secret[2], connect_secret[3]);
      DWORD blen = strlen (buf) + 1;
      status = NtWriteFile (fh, NULL, NULL, NULL, &io, buf, blen, NULL, 0);
      if (!NT_SUCCESS (status))
	{
	  __seterrno_from_nt_status (status);
	  FILE_DISPOSITION_INFORMATION fdi = { TRUE };
	  status = NtSetInformationFile (fh, &io, &fdi, sizeof fdi,
					 FileDispositionInformation);
	  if (!NT_SUCCESS (status))
	    debug_printf ("Setting delete dispostion failed, status = %y",
			  status);
	}
      else
	{
	  set_sun_path (sun_path);
	  res = 0;
	}
      NtClose (fh);
    }
#undef un_addr

  return res;
}

int
fhandler_socket_local::connect (const struct sockaddr *name, int namelen)
{
  struct sockaddr_storage sst;
  handshake_part client;
  int type = 0;
  bool reset = (name->sa_family == AF_UNSPEC
		&& get_socket_type () == SOCK_DGRAM);

  if (reset)
    {
      if (connect_state () == unconnected)
	return 0;
      /* To reset a connected DGRAM socket, call Winsock's connect
	 function with the address member of the sockaddr structure
	 filled with zeroes. */
      memset (&sst, 0, sizeof sst);
      sst.ss_family = get_addr_family ();
    }
  else if (get_inet_addr_local (name, namelen, &sst, &namelen, &type,
				client.secret) == SOCKET_ERROR)
    return SOCKET_ERROR;

  if (get_socket_type () != type && !reset)
    {
      WSASetLastError (WSAEPROTOTYPE);
      set_winsock_errno ();
      return SOCKET_ERROR;
    }

  if (reset)
    set_peer_sun_path (NULL);
  else if (get_socket_type () == SOCK_DGRAM || connect_state () == unconnected
	   || connect_state () == connect_failed)
    set_peer_sun_path (name->sa_data);

  bool with_handshake = get_socket_type () == SOCK_STREAM && !no_getpeereid ();

  /* Initialize connect state to "connect_pending".  In the SOCK_STREAM
     case, the state is ultimately set to "connected" or "connect_failed" in
     wait_for_events when the FD_CONNECT event occurs.  Note that the
     underlying OS sockets are always non-blocking in this case and a
     successfully initiated non-blocking Winsock connect always returns
     WSAEWOULDBLOCK.  Thus it's safe to rely on event handling.  For DGRAM
     sockets, however, connect can return immediately.

     Check for either unconnected or connect_failed since in both cases it's
     allowed to retry connecting the socket.  It's also ok (albeit ugly) to
     call connect to check if a previous non-blocking connect finished. */
  int res;
  if (handshake && handshake->state == handshake_refused)
    {
      /* Winsock can't connect it again. */
      WSASetLastError (WSAECONNREFUSED);
      res = SOCKET_ERROR;
    }
  else
    {
      /* Don't move this into af_local_connect which may be called via select,
	 possibly running under another identity. */
      client.cred = { getpid (), geteuid (), getegid () };
      res = try_connect ((struct sockaddr *) &sst, namelen,
			 with_handshake ? &client : NULL);
    }
  if (!res)
    {
      if (reset)
	connect_state (unconnected);
      else if (get_socket_type () == SOCK_DGRAM && handshake)
	memcpy (handshake->server.secret, client.secret, sizeof client.secret);
    }
  else if (WSAGetLastError () == WSAEWOULDBLOCK
	   && !(is_nonblocking () && async_io ()))
    {
      /* The server's accept () waits for the client's part of the handshake.
	 So if this doesn't wait for the server, try to send that right now,
	 instead of when the program calls select () etc.  It's usually
	 connected in less than 1 ms. */
      if (is_nonblocking () && with_handshake && hold_events ())
	{
	  WaitForSingleObject (wsock_evt, 10);
	  drop_events ();
	}
      res = wait_for_events (FD_CONNECT | FD_CLOSE, 0);
    }

  if (res)
    {
      DWORD err = WSAGetLastError ();

      /* Something other than Cygwin has connected it. */
      if (err == WSAEISCONN && connect_state () == connect_pending)
	connect_state (connected);
      /* Winsock returns WSAEWOULDBLOCK if the non-blocking socket cannot be
         conected immediately.  Convert to POSIX/Linux compliant EINPROGRESS. */
      else if (is_nonblocking () && err == WSAEWOULDBLOCK)
	WSASetLastError (WSAEINPROGRESS);
      /* Any other error except WSAEALREADY means the connect failed.  After
	 WSAEINTR it goes on, and select () etc. can wait for it. */
      else if (connect_state () == connect_pending && err != WSAEALREADY
	       && err != WSAEINTR)
	connect_state (connect_failed);
      set_winsock_errno ();
    }

  return res;
}

int
fhandler_socket_local::listen (int backlog)
{
  struct sockaddr_in own;
  int own_len = sizeof own;

  /* As soon as it listens, a client might look for this. */
  if (get_socket_type () == SOCK_STREAM && connect_state () == unconnected
      && !user_proof
      && !::getsockname (get_socket (), (struct sockaddr *) &own, &own_len))
    prove_user (own.sin_port, 0);

  int res = ::listen (get_socket (), backlog);
  if (res && WSAGetLastError () == WSAEINVAL)
    {
      /* It's perfectly valid to call listen on an unbound INET socket.
	 In this case the socket is automatically bound to an unused
	 port number, listening on all interfaces.  On WinSock, listen
	 fails with WSAEINVAL when it's called on an unbound socket.
	 So we have to bind manually here to have POSIX semantics. */
      if (get_addr_family () == AF_INET)
	{
	  struct sockaddr_in sin;
	  sin.sin_family = AF_INET;
	  sin.sin_port = 0;
	  sin.sin_addr.s_addr = INADDR_ANY;
	  if (!::bind (get_socket (), (struct sockaddr *) &sin, sizeof sin))
	    res = ::listen (get_socket (), backlog);
	}
      else if (get_addr_family () == AF_INET6)
	{
	  struct sockaddr_in6 sin6;
	  memset (&sin6, 0, sizeof sin6);
	  sin6.sin6_family = AF_INET6;
	  if (!::bind (get_socket (), (struct sockaddr *) &sin6, sizeof sin6))
	    res = ::listen (get_socket (), backlog);
	}
    }
  if (!res)
    {
      if (get_addr_family () == AF_LOCAL && get_socket_type () == SOCK_STREAM)
	af_local_set_cred ();
      connect_state (listener);	/* gets set to connected on accepted socket. */
    }
  else
    set_winsock_errno ();
  return res;
}

int
fhandler_socket_local::accept4 (struct sockaddr *peer, int *len, int flags)
{
  int ret = -1;
  /* Allows NULL peer and len parameters. */
  struct sockaddr_storage lpeer;
  int llen = sizeof (struct sockaddr_storage);

  /* Windows event handling does not check for the validity of the desired
     flags so we have to do it here. */
  if (connect_state () != listener)
    {
      WSASetLastError (WSAEINVAL);
      set_winsock_errno ();
      return -1;
    }

  SOCKET res = INVALID_SOCKET;
  while (!(res = wait_for_events (FD_ACCEPT | FD_CLOSE, 0))
	 && (res = ::accept (get_socket (), (struct sockaddr *) &lpeer, &llen))
	    == INVALID_SOCKET
	 && WSAGetLastError () == WSAEWOULDBLOCK)
    ;
  if (res == INVALID_SOCKET)
    set_winsock_errno ();
  else
    {
      fhandler_socket_local *sock = (fhandler_socket_local *)
				    build_fh_dev (dev ());
      if (!sock || sock->set_socket_handle (res, get_addr_family (),
					    get_socket_type (), flags) != 0)
	{
	  delete sock;
	  ::closesocket (res);
	  return -1;
	}
      sock->async_io (false); /* set_socket_handle disables async. */
      sock->set_sun_path (get_sun_path ());
      sock->set_peer_sun_path (get_peer_sun_path ());
      if (get_socket_type () == SOCK_STREAM)
	{
	  /* Don't forget to copy credentials from accepting socket to
	     accepted socket and start transaction on accepted socket!
	     This waits for the client, so don't lock the descriptor table
	     yet, but don't let a child inherit the socket meanwhile. */
	  af_local_copy (sock);
	  sock->set_close_on_exec (true);
	  if (sock->af_local_accept () == -1)
	    {
	      set_winsock_errno ();
	      sock->close ();
	      delete sock;
	      return -1;
	    }
	}

      cygheap_fdnew fd;

      if (fd < 0)
	{
	  sock->close ();
	  delete sock;
	  return -1;
	}
      sock->set_close_on_exec (!!(flags & SOCK_CLOEXEC));
      /* No locking necessary at this point. */
      sock->wsock_events->events = wsock_events->events | FD_WRITE;
      sock->wsock_events->owner = wsock_events->owner;
      sock->connect_state (connected);
      fd = sock;
      if (fd <= 2)
	set_std_handle (fd);
      ret = fd;
      if (peer)
	{
	  /* FIXME: Right now we have no way to determine the bound socket
	     name of the peer's socket.  For now we just fake an unbound
	     socket on the other side. */
	  static struct sockaddr_un un = { AF_LOCAL, "" };
	  memcpy (peer, &un, MIN (*len, (int) sizeof (un.sun_family)));
	  *len = (int) sizeof (un.sun_family);
	}
    }
  return ret;
}

int
fhandler_socket_local::getsockname (struct sockaddr *name, int *namelen)
{
  struct sockaddr_un sun;

  sun.sun_family = AF_LOCAL;
  sun.sun_path[0] = '\0';
  if (get_sun_path ())
    strncat (sun.sun_path, get_sun_path (), UNIX_PATH_MAX - 1);
  memcpy (name, &sun, MIN (*namelen, (int) SUN_LEN (&sun) + 1));
  *namelen = (int) SUN_LEN (&sun) + (get_sun_path () ? 1 : 0);
  return 0;
}

int
fhandler_socket_local::getpeername (struct sockaddr *name, int *namelen)
{
  /* Always use a local big enough buffer and truncate later as necessary
     per POSIX.  WinSock unfortunately only returns WSAEFAULT if the buffer
     is too small. */
  struct sockaddr_storage sock;
  int len = sizeof sock;
  int res = wsock_getpeername (&sock, &len);
  if (res)
    set_winsock_errno ();
  else
    {
      struct sockaddr_un sun;
      memset (&sun, 0, sizeof sun);
      sun.sun_family = AF_LOCAL;
      sun.sun_path[0] = '\0';
      if (get_peer_sun_path ())
	strncat (sun.sun_path, get_peer_sun_path (), UNIX_PATH_MAX - 1);
      memcpy (name, &sun, MIN (*namelen, (int) SUN_LEN (&sun) + 1));
      *namelen = (int) SUN_LEN (&sun) + (get_peer_sun_path () ? 1 : 0);
    }
  return res;
}

ssize_t
fhandler_socket_local::recv_internal (LPWSAMSG wsamsg, bool use_recvmsg)
{
  ssize_t res = 0;
  DWORD ret = 0, wret;
  int evt_mask = FD_READ;
  LPWSABUF &wsabuf = wsamsg->lpBuffers;
  ULONG &wsacnt = wsamsg->dwBufferCount;
  static NO_COPY LPFN_WSARECVMSG WSARecvMsg;
  int orig_namelen = wsamsg->namelen;
  datagram_header header = {};
  WSABUF with_header[wsacnt + 1];

  if (get_socket_type () == SOCK_DGRAM)
    {
      with_header[0] = { sizeof header, (char *) &header };
      memcpy (with_header + 1, wsabuf, wsacnt * sizeof *wsabuf);
      wsabuf = with_header;
      ++wsacnt;
    }

  /* CV 2014-10-26: Do not check for the connect_state at this point.  In
     certain scenarios there's no way to check the connect state reliably.
     Example (hexchat): Parent process creates socket, forks, child process
     calls connect, parent process calls read.  Even if the event handling
     allows to check for FD_CONNECT in the parent, there is always yet another
     scenario we can easily break.  But never_readable () covers this one. */
  if (never_readable ())
    {
      set_errno (EINVAL);
      return SOCKET_ERROR;
    }

  DWORD wait_flags = wsamsg->dwFlags;
  bool waitall = !!(wait_flags & MSG_WAITALL);

  /* Out-of-band data not supported by AF_LOCAL */
  if (wsamsg->dwFlags & MSG_OOB)
    {
      set_errno (EOPNOTSUPP);
      return SOCKET_ERROR;
    }

  wsamsg->dwFlags &= (MSG_PEEK | MSG_DONTROUTE);
  if (use_recvmsg)
    {
      if (!WSARecvMsg
	  && get_ext_funcptr (get_socket (), &WSARecvMsg) == SOCKET_ERROR)
	{
	  if (wsamsg->Control.len > 0)
	    {
	      set_winsock_errno ();
	      return SOCKET_ERROR;
	    }
	  use_recvmsg = false;
	}
      else /* Only MSG_PEEK is supported by WSARecvMsg. */
	wsamsg->dwFlags &= MSG_PEEK;
    }
  if (waitall)
    {
      if (get_socket_type () != SOCK_STREAM)
	{
	  WSASetLastError (WSAEOPNOTSUPP);
	  set_winsock_errno ();
	  return SOCKET_ERROR;
	}
      if (is_nonblocking () || (wsamsg->dwFlags & MSG_PEEK))
	waitall = false;
    }

  /* Winsock doesn't know about a shutdown () before connect ().  What arrives
     after that might be the server's part of the handshake.  On Linux, the
     server couldn't send anything. */
  if (saw_shutdown_read () && get_socket_type () == SOCK_STREAM)
    {
      WSASetLastError (WSAESHUTDOWN);
      res = SOCKET_ERROR;
    }
  /* Note: Don't call WSARecvFrom(MSG_PEEK) without actually having data
     waiting in the buffers, otherwise the event handling gets messed up
     for some reason. */
  else while (!(res = wait_for_events (evt_mask | FD_CLOSE, wait_flags))
	 || saw_shutdown_read ())
    {
      DWORD dwFlags = wsamsg->dwFlags;
      if (use_recvmsg)
	res = WSARecvMsg (get_socket (), wsamsg, &wret, NULL, NULL);
      /* This is working around a really weird problem in WinSock.

	 Assume you create a socket, fork the process (thus duplicating
	 the socket), connect the socket in the child, then call recv
	 on the original socket handle in the parent process.
	 In this scenario, calls to WinSock's recvfrom and WSARecvFrom
	 in the parent will fail with WSAEINVAL, regardless whether both
	 address parameters, name and namelen, are NULL or point to valid
	 storage.  However, calls to recv and WSARecv succeed as expected.
	 Per MSDN, WSAEINVAL in the context of recv means  "The socket has not
	 been bound".  It is as if the recvfrom functions test if the socket
	 is bound locally, but in the parent process, WinSock doesn't know
	 about that and fails, while the same test is omitted in the recv
	 functions.

	 This also covers another weird case: WinSock returns WSAEFAULT if
	 namelen is a valid pointer while name is NULL.  Both parameters are
	 ignored for TCP sockets, so this only occurs when using UDP socket. */
      else if (!wsamsg->name || get_socket_type () == SOCK_STREAM)
	res = WSARecv (get_socket (), wsabuf, wsacnt, &wret, &dwFlags,
		       NULL, NULL);
      else
	res = WSARecvFrom (get_socket (), wsabuf, wsacnt, &wret,
			   &dwFlags, wsamsg->name, &wsamsg->namelen,
			   NULL, NULL);
      if (get_socket_type () == SOCK_DGRAM
	  && (!res || WSAGetLastError () == WSAEMSGSIZE))
	{
	  /* See af_local_datagram (). */
	  if (wret < sizeof header || memcmp (header.receiver, connect_secret,
					      sizeof connect_secret))
	    {
	      /* WSARecvMsg () might have added MSG_TRUNC. */
	      if (wsamsg->dwFlags &= MSG_PEEK)
		wsock_recv (get_socket (), &header, sizeof header, 0);
	      /* From now on, let evaluate_events () look at them, too.  That
		 keeps to the timeout, even if more and more arrive. */
	      wait_flags |= MSG_PEEK;
	      continue;
	    }
	  wret -= sizeof header;
	}
      if (!res)
	{
	  ret += wret;
	  /* 0 bytes mean that the peer has closed the connection. */
	  if (!waitall || !wret)
	    break;
	  while (wsacnt && wsabuf->len <= wret)
	    {
	      wret -= wsabuf->len;
	      ++wsabuf;
	      --wsacnt;
	    }
	  if (!wsacnt)
	    break;
	  wsabuf->len -= wret;
	  wsabuf->buf += wret;
	}
      else if (WSAGetLastError () != WSAEWOULDBLOCK)
	break;
      else if (saw_shutdown_read ())
	{
	  /* Nothing is there. */
	  WSASetLastError (WSAESHUTDOWN);
	  break;
	}
    }

  if (res)
    {
      /* According to SUSv3, errno isn't set in that case and no error
	 condition is returned. */
      if (WSAGetLastError () == WSAEMSGSIZE)
	ret += wret;
      else if (!ret)
	{
	  /* ESHUTDOWN isn't defined for recv in SUSv3.  Simply EOF is returned
	     in this case. */
	  if (WSAGetLastError () == WSAESHUTDOWN)
	    ret = 0;
	  else
	    {
	      set_winsock_errno ();
	      return SOCKET_ERROR;
	    }
	}
    }

  if (wsamsg->name != NULL && orig_namelen >= (int) sizeof (sa_family_t))
    {
      /* WSARecvFrom copied the sockaddr_in block to wsamsg->name.  We have to
	 overwrite it with a sockaddr_un block.  For datagram sockets we
	 generate a sockaddr_un with a filename analogue to abstract socket
	 names under Linux.  See `man 7 unix' under Linux for a description. */
      sockaddr_un *un = (sockaddr_un *) wsamsg->name;
      un->sun_family = AF_LOCAL;
      int len = orig_namelen - offsetof (struct sockaddr_un, sun_path);
      if (len > 0)
	{
	  if (get_socket_type () == SOCK_DGRAM)
	    {
	      if (len >= SENDER_NAME_LEN)
		{
		  __small_sprintf (un->sun_path + 1, SENDER_NAME,
			       ((struct sockaddr_in *) wsamsg->name)->sin_port,
			       header.sender[0], header.sender[1],
			       header.sender[2], header.sender[3]);
		  wsamsg->namelen = offsetof (struct sockaddr_un, sun_path)
				    + SENDER_NAME_LEN;
		}
	      else
		wsamsg->namelen = offsetof (struct sockaddr_un, sun_path) + 1;
	      un->sun_path[0] = '\0';
	    }
	  else if (!get_peer_sun_path ())
	    wsamsg->namelen = sizeof (sa_family_t);
	  else
	    {
	      memset (un->sun_path, 0, len);
	      strncpy (un->sun_path, get_peer_sun_path (), len);
	      if (un->sun_path[len - 1] == '\0')
		len = strlen (un->sun_path) + 1;
	      if (len > UNIX_PATH_MAX)
		len = UNIX_PATH_MAX;
	      wsamsg->namelen = offsetof (struct sockaddr_un, sun_path) + len;
	    }
	}
    }

  return ret;
}

/* WSAMSG->name is the name of a socket's file, or NULL. */
ssize_t
fhandler_socket_local::send_internal (LPWSAMSG wsamsg, int flags)
{
  struct sockaddr_storage sst;
  datagram_header header = {};
  int type = SOCK_DGRAM;

  if (wsamsg->name)
    {
      if (get_inet_addr_local (wsamsg->name, wsamsg->namelen, &sst,
			       &wsamsg->namelen, &type, header.receiver)
	  == SOCKET_ERROR)
	return SOCKET_ERROR;
      wsamsg->name = (struct sockaddr *) &sst;
    }
  if (get_socket_type () != SOCK_DGRAM)
    return fhandler_socket_wsock::send_internal (wsamsg, flags);

  /* Don't tell the secret of a stream socket to whoever has the UDP port with
     the same number. */
  if (type != SOCK_DGRAM)
    {
      set_errno (EPROTOTYPE);
      return SOCKET_ERROR;
    }
  if (!wsamsg->name && handshake)
    memcpy (header.receiver, handshake->server.secret, sizeof header.receiver);
  memcpy (header.sender, connect_secret, sizeof header.sender);

  WSABUF with_header[wsamsg->dwBufferCount + 1];
  with_header[0] = { sizeof header, (char *) &header };
  memcpy (with_header + 1, wsamsg->lpBuffers,
	  wsamsg->dwBufferCount * sizeof *with_header);
  wsamsg->lpBuffers = with_header;
  ++wsamsg->dwBufferCount;
  ssize_t ret = fhandler_socket_wsock::send_internal (wsamsg, flags);
  return ret < 0 ? ret : ret - sizeof header;
}

ssize_t
fhandler_socket_local::sendto (const void *in_ptr, size_t len, int flags,
			       const struct sockaddr *to, int tolen)
{
  char *ptr = (char *) in_ptr;

  /* Out-of-band data not supported by AF_LOCAL */
  if (flags & MSG_OOB)
    {
      set_errno (EOPNOTSUPP);
      return SOCKET_ERROR;
    }

  /* size_t is 64 bit, but the len member in WSABUF is 32 bit.
     Split buffer if necessary. */
  DWORD bufcnt = len / UINT32_MAX + ((!len || (len % UINT32_MAX)) ? 1 : 0);
  WSABUF wsabuf[bufcnt];
  WSAMSG wsamsg = { (struct sockaddr *) to, tolen,
		    wsabuf, bufcnt,
		    { 0,  NULL },
		    0 };
  /* Don't use len as loop condition, it could be 0. */
  for (WSABUF *wsaptr = wsabuf; bufcnt--; ++wsaptr)
    {
      wsaptr->len = MIN (len, UINT32_MAX);
      wsaptr->buf = ptr;
      len -= wsaptr->len;
      ptr += wsaptr->len;
    }
  return send_internal (&wsamsg, flags);
}

ssize_t
fhandler_socket_local::sendmsg (const struct msghdr *msg, int flags)
{
  /* TODO: Descriptor passing on AF_LOCAL sockets. */

  /* Out-of-band data not supported by AF_LOCAL */
  if (flags & MSG_OOB)
    {
      set_errno (EOPNOTSUPP);
      return SOCKET_ERROR;
    }

  WSABUF wsabuf[msg->msg_iovlen];
  WSABUF *wsaptr = wsabuf;
  const struct iovec *iovptr = msg->msg_iov;
  for (int i = 0; i < msg->msg_iovlen; ++i)
    {
      wsaptr->len = iovptr->iov_len;
      (wsaptr++)->buf = (char *) (iovptr++)->iov_base;
    }
  /* Disappointing but true:  Even if WSASendMsg is supported, it's only
     supported for datagram and raw sockets. */
  DWORD controllen = (DWORD) (get_socket_type () == SOCK_STREAM
			      || get_addr_family () == AF_LOCAL
			      ? 0 : msg->msg_controllen);
  WSAMSG wsamsg = { (struct sockaddr *) msg->msg_name, (int) msg->msg_namelen,
		    wsabuf, (DWORD) msg->msg_iovlen,
		    { controllen, (char *) msg->msg_control },
		    0 };
  return send_internal (&wsamsg, flags);
}

void
fhandler_socket_local::set_sun_path (const char *path)
{
  sun_path = path ? cstrdup (path) : NULL;
}

void
fhandler_socket_local::set_peer_sun_path (const char *path)
{
  peer_sun_path = path ? cstrdup (path) : NULL;
}

int
fhandler_socket_local::getpeereid (pid_t *pid, uid_t *euid, gid_t *egid)
{
  if (get_socket_type () != SOCK_STREAM)
    {
      set_errno (EINVAL);
      return -1;
    }
  if (no_getpeereid ())
    {
      set_errno (ENOTSUP);
      return -1;
    }
  /* Another descriptor or process might have got them from the server. */
  if (!sec_peer_pid && handshake && handshake->state == handshake_done)
    af_local_copy_server ();
  /* sec_peer_sid is only valid if we know who the peer is. */
  if (connect_state () != connected || !sec_peer_pid || !sec_peer_sid[0])
    {
      set_errno (ENOTCONN);
      return -1;
    }

  cygpsid sid (sec_peer_sid);
  uid_t peer_uid = sid.get_uid (NULL);
  /* For many functions, -1 means to change nothing. */
  if (peer_uid == ILLEGAL_UID)
    {
      set_errno (ENOTCONN);
      return -1;
    }
  /* Windows doesn't tell us the peer's groups.  So only believe what it has
     sent if it's our own user with our own group. */
  gid_t peer_gid = sec_peer_gid;
  if (peer_gid != getegid () || sid != cygheap->user.sid ())
    {
      struct passwd *pw = internal_getpwsid (sid);
      peer_gid = pw ? pw->pw_gid : ILLEGAL_GID;
    }
  /* If the process has ended, its ID does no harm, but it mustn't be that of
     another user's process. */
  pid_t peer_pid = sec_peer_pid;
  pinfo p (peer_pid);
  if (peer_pid < 0 || (p && p->uid != peer_uid))
    peer_pid = 0;

  __try
    {
      if (pid)
	*pid = peer_pid;
      if (euid)
	*euid = peer_uid;
      if (egid)
	*egid = peer_gid;
      return 0;
    }
  __except (EFAULT) {}
  __endtry
  return -1;
}

int
fhandler_socket_local::setsockopt (int level, int optname, const void *optval,
				   socklen_t optlen)
{
  int ret = -1;

  /* Preprocessing setsockopt. */
  switch (level)
    {
    case SOL_SOCKET:
      switch (optname)
	{
	case SO_PEERCRED:
	  /* Switch off the AF_LOCAL handshake and thus SO_PEERCRED handling
	     for AF_LOCAL/SOCK_STREAM sockets.  This allows to handle special
	     situations in which connect is called before a listening socket
	     accepts connections.
	     FIXME: In the long run we should find a more generic solution
	     which doesn't require a blocking handshake in accept/connect
	     to exchange SO_PEERCRED credentials. */
	  /* Temporary: Allow SO_PEERCRED to only be zeroed. Two ways to
	     accomplish this: pass NULL,0 for optval,optlen; or pass the
	     address,length of an '(int) 0' set up by the caller. */
	  if ((!optval && !optlen) ||
		(optlen == (socklen_t) sizeof (int) && !*(int *) optval))
	    ret = af_local_set_no_getpeereid ();
	  else
	    set_errno (EINVAL);
	  return ret;

	case SO_REUSEADDR:
	  saw_reuseaddr (*(int *) optval);
	  return 0;

	case SO_RCVTIMEO:
	case SO_SNDTIMEO:
	  if (optlen < (socklen_t) sizeof (struct timeval))
	    {
	      set_errno (EINVAL);
	      return ret;
	    }
	  if (timeval_to_ms ((struct timeval *) optval,
			     (optname == SO_RCVTIMEO) ? rcvtimeo ()
						      : sndtimeo ()))
	    return 0;
	  set_errno (EDOM);
	  return -1;

	case SO_DEBUG:
	case SO_RCVBUF:
	case SO_RCVLOWAT:
	case SO_SNDBUF:
	case SO_SNDLOWAT:
	  break;

	default:
	  /* AF_LOCAL sockets simply ignore all other SOL_SOCKET options. */
	  return 0;
	}
      break;

    default:
      set_errno (ENOPROTOOPT);
      return -1;
    }

  /* Call Winsock setsockopt */
  ret = ::setsockopt (get_socket (), level, optname, (const char *) optval,
		      optlen);
  if (ret == SOCKET_ERROR)
    {
      set_winsock_errno ();
      return ret;
    }

  if (optlen == (socklen_t) sizeof (int))
    debug_printf ("setsockopt optval=%x", *(int *) optval);

  /* Postprocessing setsockopt, setting fhandler_socket members, etc. */
  switch (level)
    {
    case SOL_SOCKET:
      switch (optname)
	{
	case SO_RCVBUF:
	  rmem (*(int *) optval);
	  break;

	case SO_SNDBUF:
	  wmem (*(int *) optval);
	  break;

	default:
	  break;
	}
      break;

    default:
      break;
    }

  return ret;
}

int
fhandler_socket_local::getsockopt (int level, int optname, const void *optval,
				   socklen_t *optlen)
{
  int ret = -1;

  /* Preprocessing getsockopt.*/
  switch (level)
    {
    case SOL_SOCKET:
      switch (optname)
	{
	case SO_PEERCRED:
	  {
	    struct ucred *cred = (struct ucred *) optval;

	    if (*optlen < (socklen_t) sizeof *cred)
	      {
		set_errno (EINVAL);
		return ret;
	      }
	    ret = getpeereid (&cred->pid, &cred->uid, &cred->gid);
	    if (!ret)
	      *optlen = (socklen_t) sizeof *cred;
	    return ret;
	  }

	case SO_REUSEADDR:
	  {
	    unsigned int *reuseaddr = (unsigned int *) optval;

	    if (*optlen < (socklen_t) sizeof *reuseaddr)
	      {
		set_errno (EINVAL);
		return -1;
	      }
	    *reuseaddr = saw_reuseaddr();
	    *optlen = (socklen_t) sizeof *reuseaddr;
	    return 0;
	  }

	case SO_RCVTIMEO:
	case SO_SNDTIMEO:
	  {
	    struct timeval *time_out = (struct timeval *) optval;

	    if (*optlen < (socklen_t) sizeof *time_out)
	      {
		set_errno (EINVAL);
		return ret;
	      }
	    DWORD ms = (optname == SO_RCVTIMEO) ? rcvtimeo () : sndtimeo ();
	    if (ms == 0 || ms == INFINITE)
	      {
		time_out->tv_sec = 0;
		time_out->tv_usec = 0;
	      }
	    else
	      {
		time_out->tv_sec = ms / MSPERSEC;
		time_out->tv_usec = ((ms % MSPERSEC) * USPERSEC) / MSPERSEC;
	      }
	    *optlen = (socklen_t) sizeof *time_out;
	    return 0;
	  }

	case SO_TYPE:
	  {
	    unsigned int *type = (unsigned int *) optval;
	    *type = get_socket_type ();
	    *optlen = (socklen_t) sizeof *type;
	    return 0;
	  }

	case SO_ACCEPTCONN:
	case SO_DEBUG:
	case SO_ERROR:
	case SO_RCVBUF:
	case SO_RCVLOWAT:
	case SO_SNDBUF:
	case SO_SNDLOWAT:
	  break;

	/* AF_LOCAL sockets simply ignore all other SOL_SOCKET options. */

	case SO_LINGER:
	  {
	    struct linger *linger = (struct linger *) optval;
	    memset (linger, 0, sizeof *linger);
	    *optlen = (socklen_t) sizeof *linger;
	    return 0;
	  }

	default:
	  {
	    unsigned int *val = (unsigned int *) optval;
	    *val = 0;
	    *optlen = (socklen_t) sizeof *val;
	    return 0;
	  }
	}
      break;

    default:
      set_errno (ENOPROTOOPT);
      return -1;
    }

  /* Call Winsock getsockopt */
  ret = ::getsockopt (get_socket (), level, optname, (char *) optval,
		      (int *) optlen);
  if (ret == SOCKET_ERROR)
    {
      set_winsock_errno ();
      return ret;
    }

  /* Postprocessing getsockopt, setting fhandler_socket members, etc. */
  switch (level)
    {
    case SOL_SOCKET:
      switch (optname)
	{
	case SO_ERROR:
	  {
	    int *e = (int *) optval;
	    debug_printf ("WinSock SO_ERROR = %d", *e);
	    *e = find_winsock_errno (*e);
	  }
	  break;

	default:
	  break;
	}
      break;
    default:
      break;
    }

  return ret;
}
