/* transport_pipes.cc

   Written by Robert Collins <rbtcollins@hotmail.com>

This file is part of Cygwin.

This software is a copyrighted work licensed under the terms of the
Cygwin license.  Please consult the file "CYGWIN_LICENSE" for
details. */

/* to allow this to link into cygwin and the .dll, a little magic is needed. */
#ifdef __OUTSIDE_CYGWIN__
#include "woutsup.h"
#include <ntdef.h>
#include <sddl.h>
#else
#include "winsup.h"
#endif

#include <sys/types.h>

#include <assert.h>
#include <netdb.h>
#include <pthread.h>
#include <unistd.h>
#include <wchar.h>
#include <sys/cygwin.h>

#include "cygerrno.h"
#include "transport.h"
#include "transport_pipes.h"

#ifndef __INSIDE_CYGWIN__
#include "cygserver.h"
#include "cygserver_ipc.h"
#else
#include "security.h"
#include "ntdll.h"
#endif

#ifdef __INSIDE_CYGWIN__
#define SET_ERRNO(err)	set_errno (err)
#else
#define SET_ERRNO(err)	errno = (err)
#endif

/* Return whether the pipe belongs to SYSTEM, to the administrators, or to the
   user of this process, even if it acts as another one now.  If not, somebody
   has created it in place of cygserver, to get passwords, to send false account
   information, or to impersonate an administrator. */
#ifdef __INSIDE_CYGWIN__

static bool
is_trusted (HANDLE pipe)
{
  cygsid user;
  cygpsid owner;
  BOOLEAN dummy;
  ULONG size;
  struct
  {
    SECURITY_DESCRIPTOR header;
    BYTE owner[SECURITY_MAX_SID_SIZE];
  } sd;

  return NT_SUCCESS (NtQuerySecurityObject (pipe, OWNER_SECURITY_INFORMATION,
					    &sd, sizeof sd, &size))
	 && NT_SUCCESS (RtlGetOwnerSecurityDescriptor (&sd, (PSID *) &owner,
						       &dummy))
	 && NT_SUCCESS (NtQueryInformationToken (hProcToken, TokenUser, &user,
						 sizeof user, &size))
	 && (owner == well_known_system_sid || owner == well_known_admins_sid
	     || owner == user);
}

#else /* cygserver -S */

static bool
is_trusted (HANDLE pipe)
{
  struct
  {
    SECURITY_DESCRIPTOR header;
    BYTE owner[SECURITY_MAX_SID_SIZE];
  } sd;
  struct
  {
    TOKEN_USER header;
    BYTE sid[SECURITY_MAX_SID_SIZE];
  } user;
  PSID owner;
  BOOL dummy;
  DWORD size;
  HANDLE token;

  if (!GetKernelObjectSecurity (pipe, OWNER_SECURITY_INFORMATION, &sd,
				sizeof sd, &size)
      || !GetSecurityDescriptorOwner (&sd, &owner, &dummy) || !owner
      || !OpenProcessToken (GetCurrentProcess (), TOKEN_QUERY, &token))
    return false;
  bool same_user = GetTokenInformation (token, TokenUser, &user, sizeof user,
					&size)
		   && EqualSid (owner, user.header.User.Sid);
  CloseHandle (token);
  return same_user || IsWellKnownSid (owner, WinLocalSystemSid)
	 || IsWellKnownSid (owner, WinBuiltinAdministratorsSid);
}

#endif

enum
  {
    MAX_WAIT_NAMED_PIPE_RETRY = 64,
    WAIT_NAMED_PIPE_TIMEOUT = 10 // milliseconds
  };

#ifndef __INSIDE_CYGWIN__

transport_layer_pipes::transport_layer_pipes (const HANDLE hPipe)
  : _hPipe (hPipe),
    _is_accepted_endpoint (true),
    _is_listening_endpoint (false)
{
  assert (_hPipe);
  assert (_hPipe != INVALID_HANDLE_VALUE);
  _pipe_name[0] = L'\0';

  /* Ask Windows who the client is, because it might lie.  Do it now, because
     no other process can get the client's pid while this handle is open. */
  ULONG winpid;
  if (GetNamedPipeClientProcessId (_hPipe, &winpid))
    _client_process = OpenProcess (PROCESS_ALL_ACCESS, FALSE, winpid);
}

#endif /* !__INSIDE_CYGWIN__ */

transport_layer_pipes::transport_layer_pipes ()
  : _hPipe (NULL),
    _is_accepted_endpoint (false),
    _is_listening_endpoint (false)
{
  wchar_t cyg_instkey[18];

  wchar_t *p = wcpcpy (_pipe_name, PIPE_NAME_PREFIX);
  if (!cygwin_internal (CW_GET_INSTKEY, cyg_instkey))
    wcpcpy (wcpcpy (p, cyg_instkey), PIPE_NAME_SUFFIX);
}

transport_layer_pipes::~transport_layer_pipes ()
{
  close ();
}

#ifndef __INSIDE_CYGWIN__

static HANDLE listen_pipe;
static HANDLE connect_pipe;

static SECURITY_ATTRIBUTES pipe_sec = { sizeof (SECURITY_ATTRIBUTES),
					NULL,
					FALSE };

/* A client that comes through the network, e.g. with \\localhost\pipe\..., can
   choose what GetNamedPipeClientProcessId returns. */
#define PIPE_MODE (PIPE_TYPE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS)

/* Everyone may connect, which needs GENERIC_READ | GENERIC_WRITE.  But only the
   owner may create instances of the pipe, because whoever has one gets requests
   of others, e.g. with passwords.  So this leaves FILE_CREATE_PIPE_INSTANCE out
   of GENERIC_WRITE, and Windows allows clients to ask for that nevertheless. */
#define PIPE_DACL "D:(A;;FA;;;OW)(A;;0x12019b;;;WD)"

/* Clients only trust a pipe if it belongs to SYSTEM, to the administrators or
   to their own user.  So if cygserver has administrator's rights, let it belong
   to these, and not to the user who has started it. */
static bool
init_pipe_sec ()
{
  BOOL is_admin;
  return CheckTokenMembership (NULL, admininstrator_group_sid, &is_admin)
	 && ConvertStringSecurityDescriptorToSecurityDescriptorA
	      (is_admin ? "O:BA" PIPE_DACL : PIPE_DACL, SDDL_REVISION_1,
	       &pipe_sec.lpSecurityDescriptor, NULL);
}

int
transport_layer_pipes::listen ()
{
  assert (!_hPipe);
  assert (!_is_accepted_endpoint);
  assert (!_is_listening_endpoint);

  _is_listening_endpoint = true;

  debug ("Try to create named pipe: %ls", _pipe_name);

  if (!init_pipe_sec ())
    {
      system_printf ("failed to create security descriptor, error = %u",
		     GetLastError ());
      return -1;
    }

  /* We have to create the first instance of the listening pipe here, and
     we also have to create at least one instance of the client side to avoid
     a race condition.
     See https://cygwin.com/ml/cygwin/2012-11/threads.html#00144 */
  listen_pipe =
    CreateNamedPipeW (_pipe_name,
		      PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
		      PIPE_MODE, PIPE_UNLIMITED_INSTANCES,
		      0, 0, 1000, &pipe_sec);
  if (listen_pipe != INVALID_HANDLE_VALUE)
    {
      connect_pipe = CreateFileW (_pipe_name, GENERIC_READ | GENERIC_WRITE, 0,
				  &sec_all_nih, OPEN_EXISTING, 0, NULL);
      if (connect_pipe == INVALID_HANDLE_VALUE)
	{
	  CloseHandle (listen_pipe);
	  listen_pipe = INVALID_HANDLE_VALUE;
	}
    }

  if (listen_pipe == INVALID_HANDLE_VALUE)
    {
      system_printf ("failed to create named pipe: "
		     "is the daemon already running?");
      return -1;
    }

  return 0;
}

class transport_layer_pipes *
transport_layer_pipes::accept (bool *const recoverable)
{
  assert (!_hPipe);
  assert (!_is_accepted_endpoint);
  assert (_is_listening_endpoint);

  debug ("Try to create named pipe instance: %ls", _pipe_name);

  const HANDLE accept_pipe =
    CreateNamedPipeW (_pipe_name, PIPE_ACCESS_DUPLEX,
		      PIPE_MODE, PIPE_UNLIMITED_INSTANCES,
		      0, 0, 1000, &pipe_sec);

  if (accept_pipe == INVALID_HANDLE_VALUE)
    {
      debug_printf ("error creating pipe (%u).", GetLastError ());
      *recoverable = true;	// FIXME: case analysis?
      return NULL;
    }

  if (!ConnectNamedPipe (accept_pipe, NULL)
      && GetLastError () != ERROR_PIPE_CONNECTED)
    {
      debug_printf ("error connecting to pipe (%u)", GetLastError ());
      (void) CloseHandle (accept_pipe);
      *recoverable = true;	// FIXME: case analysis?
      return NULL;
    }

  return new transport_layer_pipes (accept_pipe);
}

#endif /* !__INSIDE_CYGWIN__ */

void
transport_layer_pipes::close ()
{
  // verbose: debug_printf ("closing pipe %p", _hPipe);

  if (_hPipe)
    {
      assert (_hPipe != INVALID_HANDLE_VALUE);

#ifndef __INSIDE_CYGWIN__

      if (_is_accepted_endpoint)
	{
	  (void) FlushFileBuffers (_hPipe); // Blocks until client reads.
	  (void) DisconnectNamedPipe (_hPipe);
	  (void) CloseHandle (_hPipe);
	  if (_client_process)
	    (void) CloseHandle (_client_process);
	}
      else
	(void) CloseHandle (_hPipe);

#else /* __INSIDE_CYGWIN__ */

      assert (!_is_accepted_endpoint);
      (void) ForceCloseHandle (_hPipe);

#endif /* __INSIDE_CYGWIN__ */

      _hPipe = NULL;
    }
}

ssize_t
transport_layer_pipes::read (void *const buf, const size_t len)
{
  // verbose: debug_printf ("reading from pipe %p", _hPipe);

  assert (_hPipe);
  assert (_hPipe != INVALID_HANDLE_VALUE);
  assert (!_is_listening_endpoint);

  DWORD count;
  if (!ReadFile (_hPipe, buf, len, &count, NULL))
    {
      debug_printf ("error reading from pipe (%u)", GetLastError ());
      SET_ERRNO (EINVAL);	// FIXME?
      return -1;
    }

  return count;
}

ssize_t
transport_layer_pipes::write (void *const buf, const size_t len)
{
  // verbose: debug_printf ("writing to pipe %p", _hPipe);

  assert (_hPipe);
  assert (_hPipe != INVALID_HANDLE_VALUE);
  assert (!_is_listening_endpoint);

  DWORD count;
  if (!WriteFile (_hPipe, buf, len, &count, NULL))
    {
      debug_printf ("error writing to pipe, error = %u", GetLastError ());
      SET_ERRNO (EINVAL);	// FIXME?
      return -1;
    }

  return count;
}

/*
 * This routine holds a static variable, assume_cygserver, that is set
 * if the transport has good reason to think that cygserver is
 * running, i.e. if if successfully connected to it with the previous
 * attempt.  If this is set, the code tries a lot harder to get a
 * connection, making the assumption that any failures are just
 * congestion and overloading problems.
 */

int
transport_layer_pipes::connect ()
{
  assert (!_hPipe);
  assert (!_is_accepted_endpoint);
  assert (!_is_listening_endpoint);

  static bool assume_cygserver = false;

  BOOL rc = TRUE;
  int retries = 0;

  debug_printf ("Try to connect to named pipe: %W", _pipe_name);
  while (rc)
    {
      _hPipe = CreateFileW (_pipe_name,
			    GENERIC_READ | GENERIC_WRITE,
			    FILE_SHARE_READ | FILE_SHARE_WRITE,
			    &sec_all_nih,
			    OPEN_EXISTING,
			    SECURITY_IMPERSONATION,
			    NULL);

      if (_hPipe != INVALID_HANDLE_VALUE)
	{
	  assert (_hPipe);
	  if (!is_trusted (_hPipe))
	    {
	      syscall_printf ("the pipe of cygserver belongs to another user");
	      CloseHandle (_hPipe);
	      _hPipe = NULL;
	      SET_ERRNO (ENOSYS);
	      return -1;
	    }
#ifdef __INSIDE_CYGWIN__
	  ProtectHandle (_hPipe);
#endif
	  assume_cygserver = true;
	  return 0;
	}

      _hPipe = NULL;

      if (!assume_cygserver && GetLastError () != ERROR_PIPE_BUSY)
	{
	  debug_printf ("Error opening the pipe (%u)", GetLastError ());
	  return -1;
	}

      /* Note: `If no instances of the specified named pipe exist, the
       * WaitNamedPipe function returns immediately, regardless of the
       * time-out value.'  Thus the explicit Sleep if the call fails
       * with ERROR_FILE_NOT_FOUND.
       */
      while (retries != MAX_WAIT_NAMED_PIPE_RETRY
	     && !(rc = WaitNamedPipeW (_pipe_name, WAIT_NAMED_PIPE_TIMEOUT)))
	{
	  if (GetLastError () == ERROR_FILE_NOT_FOUND)
	    Sleep (0);		// Give the server a chance.

	  retries += 1;
	}
    }

  assert (retries == MAX_WAIT_NAMED_PIPE_RETRY);

  system_printf ("lost connection to cygserver, error = %u",
		 GetLastError ());

  assume_cygserver = false;

  return -1;
}

#ifndef __INSIDE_CYGWIN__

bool
transport_layer_pipes::impersonate_client ()
{
  assert (_hPipe);
  assert (_hPipe != INVALID_HANDLE_VALUE);
  assert (_is_accepted_endpoint);

  if (_hPipe && !ImpersonateNamedPipeClient (_hPipe))
    {
      debug_printf ("Failed to Impersonate client, (%u)", GetLastError ());
      return false;
    }

  return true;
}

bool
transport_layer_pipes::revert_to_self ()
{
  assert (_is_accepted_endpoint);

  if (!RevertToSelf ())
    {
      debug_printf ("Failed to RevertToSelf, (%u)", GetLastError ());
      return false;
    }
  return true;
}

/* Return a handle to the process at the other end of the pipe, which is valid
   as long as the connection.  Return NULL if the process isn't winpid. */
HANDLE
transport_layer_pipes::client_process (DWORD winpid)
{
  if (!_client_process || GetProcessId (_client_process) != winpid)
    {
      syscall_printf ("the client isn't process %u, or can't be opened",
		      winpid);
      return NULL;
    }
  return _client_process;
}

#endif /* !__INSIDE_CYGWIN__ */
