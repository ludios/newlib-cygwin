/* shm.cc: XSI IPC interface for Cygwin.

This file is part of Cygwin.

This software is a copyrighted work licensed under the terms of the
Cygwin license.  Please consult the file "CYGWIN_LICENSE" for
details. */

#include "winsup.h"
#include <sys/queue.h>
#include <unistd.h>

#include "pinfo.h"
#include "sigproc.h"

#include "cygserver_shm.h"
#include "cygtls.h"
#include "sync.h"
#include "ntdll.h"
#include "mmap_alloc.h"

/* These hide struct proc from cygserver_ipc.h behind a variable. */
#include "path.h"
#include "fhandler.h"
#include "dtable.h"
#include "cygheap.h"
#include "child_info.h"

/* __getpagesize is only available from libcygwin.a */
#undef SHMLBA
#define SHMLBA (wincap.allocation_granularity ())

/*
 * client_request_shm Constructors
 */

client_request_shm::client_request_shm (int shmid,
					const void *shmaddr,
					int shmflg)
  : client_request (CYGSERVER_REQUEST_SHM, &_parameters, sizeof (_parameters))
{
  _parameters.in.shmop = SHMOP_shmat;
  ipc_set_proc_info (_parameters.in.ipcblk);

  _parameters.in.atargs.shmid = shmid;
  _parameters.in.atargs.shmaddr = shmaddr;
  _parameters.in.atargs.shmflg = shmflg;

  msglen (sizeof (_parameters.in));
}

client_request_shm::client_request_shm (int shmid,
					int cmd,
					struct shmid_ds *buf)
  : client_request (CYGSERVER_REQUEST_SHM, &_parameters, sizeof (_parameters))
{
  _parameters.in.shmop = SHMOP_shmctl;
  ipc_set_proc_info (_parameters.in.ipcblk);

   _parameters.in.ctlargs.shmid = shmid;
   _parameters.in.ctlargs.cmd = cmd;
   _parameters.in.ctlargs.buf = buf;

  msglen (sizeof (_parameters.in));
}

client_request_shm::client_request_shm (const void *shmaddr)
  : client_request (CYGSERVER_REQUEST_SHM, &_parameters, sizeof (_parameters))
{
  _parameters.in.shmop = SHMOP_shmdt;
  ipc_set_proc_info (_parameters.in.ipcblk);

  _parameters.in.dtargs.shmaddr = shmaddr;

  msglen (sizeof (_parameters.in));
}

client_request_shm::client_request_shm (key_t key,
					size_t size,
					int shmflg)
  : client_request (CYGSERVER_REQUEST_SHM, &_parameters, sizeof (_parameters))
{
  _parameters.in.shmop = SHMOP_shmget;
  ipc_set_proc_info (_parameters.in.ipcblk);

  _parameters.in.getargs.key = key;
  _parameters.in.getargs.size = size;
  _parameters.in.getargs.shmflg = shmflg;

  msglen (sizeof (_parameters.in));
}

client_request_shm::client_request_shm (struct proc *p1)
  : client_request (CYGSERVER_REQUEST_SHM, &_parameters, sizeof (_parameters))
{
  _parameters.in.shmop = SHMOP_shmfork;
  ipc_set_proc_info (_parameters.in.ipcblk, true);

  _parameters.in.forkargs = *p1;
}

/* List of attached mappings, as returned by shmat. */
struct shm_attached_list {
  SLIST_ENTRY (shm_attached_list) sph_next;
  vm_object_t ptr;
  HANDLE hdl;		/* Needed to attach it in a forked child, too. */
  ULONG access;
};

static SLIST_HEAD (, shm_attached_list) sph_list;

static NO_COPY SRWLOCK shm_lock = SRWLOCK_INIT;
#define SLIST_LOCK()    (AcquireSRWLockExclusive (&shm_lock))
#define SLIST_UNLOCK()  (ReleaseSRWLockExclusive (&shm_lock))

/* Called by the parent, so that other threads don't detach anything while the
   child copies the list and duplicates the handles. */
void
lock_shms_for_fork (bool lock)
{
  if (lock)
    SLIST_LOCK ();
  else
    SLIST_UNLOCK ();
}

int
fixup_shms_after_fork ()
{
  if (!SLIST_FIRST (&sph_list))
    return 0;
  pinfo p (myself->ppid);
  struct proc parent = { myself->ppid, p->dwProcessId, p->uid, p->gid };

  /* If this fails, cygserver has been stopped or restarted, and doesn't count
     the segments anymore, but they still exist. */
  client_request_shm request (&parent);
  if (request.make_request () == -1 || request.retval () == -1)
    syscall_printf ("-1 [%d] = fixup_shms_after_fork ()", request.error_code ());
  shm_attached_list *sph_entry;
  /* Reconstruct map from list... */
  SLIST_FOREACH (sph_entry, &sph_list, sph_next)
    {
      NTSTATUS status;
      vm_object_t ptr = sph_entry->ptr;
      SIZE_T viewsize = 0;
      if (!DuplicateHandle (fork_info->parent, sph_entry->hdl,
			    GetCurrentProcess (), &sph_entry->hdl,
			    0, FALSE, DUPLICATE_SAME_ACCESS))
	api_fatal ("fixup_shms_after_fork: DuplicateHandle (%p), %E.  Terminating.",
		   sph_entry->hdl);
      status = NtMapViewOfSection (sph_entry->hdl, NtCurrentProcess (), &ptr,
				   0, 0, NULL, &viewsize, ViewShare, 0,
				   sph_entry->access);
      if (!NT_SUCCESS (status) || ptr != sph_entry->ptr)
	api_fatal ("fixup_shms_after_fork: NtMapViewOfSection (%p), status %y.  Terminating.",
		   sph_entry->ptr, status);
    }
  return 0;
}

/*
 * XSI shmaphore API.  These are exported by the DLL.
 */

extern "C" void *
shmat (int shmid, const void *shmaddr, int shmflg)
{
  syscall_printf ("shmat (shmid = %d, shmaddr = %p, shmflg = %y)",
		  shmid, shmaddr, shmflg);

  vm_object_t attach_va = NULL;
  if (shmaddr)
    {
      if (shmflg & SHM_RND)
	attach_va = (vm_object_t)((vm_offset_t)shmaddr & ~(SHMLBA-1));
      else
	attach_va = (vm_object_t)shmaddr;
      /* Don't even bother to call anything if shmaddr is NULL or
	 not aligned. */
      if (!attach_va || (vm_offset_t)attach_va % SHMLBA)
	{
	  set_errno (EINVAL);
	  return (void *) -1;
	}
    }
  /* Try allocating memory before calling cygserver. */
  shm_attached_list *sph_entry = new (shm_attached_list);
  if (!sph_entry)
    {
      set_errno (ENOMEM);
      return (void *) -1;
    }
  /* Get a handle to the file mapping.  For this special internal call to
     shmget, the key is a shmid.  The handle only has the access rights that
     this process has to the segment now, and is missing if that's none. */
  client_request_shm get_request ((key_t) shmid, 0, IPC_KEY_IS_SHMID);
  if (get_request.make_request () == -1 || get_request.retval () == -1)
    {
      int err = get_request.error_code ();
      syscall_printf ("-1 [%d] = shmat ()", err);
      delete sph_entry;
      set_errno (err == ENOENT ? EINVAL : err);
      return (void *) -1;
    }
  HANDLE hdl = get_request.objval ();
  if (!hdl)
    {
      delete sph_entry;
      set_errno (EACCES);
      return (void *) -1;
    }
  /* A forked child duplicates the handle.  An exec'ed one doesn't need it. */
  SetHandleInformation (hdl, HANDLE_FLAG_INHERIT, 0);

  ULONG access = (shmflg & SHM_RDONLY) ? PAGE_READONLY : PAGE_READWRITE;
  SECTION_BASIC_INFORMATION sbi;
  vm_object_t ptr = NULL;
  NTSTATUS status = NtQuerySection (hdl, SectionBasicInformation, &sbi,
				    sizeof sbi, NULL);
  if (NT_SUCCESS (status))
    {
      /* alloc only looks for a free address, and another thread might take it,
	 e.g. in mmap(). */
      do
	{
	  SIZE_T viewsize = sbi.MaximumSize.QuadPart;
	  ptr = attach_va ?: mmap_alloc.alloc (NULL, viewsize, false);
	  status = NtMapViewOfSection (hdl, NtCurrentProcess (), &ptr, 0,
				       viewsize, NULL, &viewsize, ViewShare,
				       MEM_TOP_DOWN, access);
	}
      while (status == STATUS_CONFLICTING_ADDRESSES && !attach_va);
    }
  if (!NT_SUCCESS (status))
    {
      __seterrno_from_nt_status (status);
      CloseHandle (hdl);
      delete sph_entry;
      return (void *) -1;
    }
  /* Use returned ptr address as is, so it's stored using the exact value
     in cygserver. */
  client_request_shm request (shmid, ptr, shmflg & ~SHM_RND);
  if (request.make_request () == -1 || request.ptrval () == NULL)
    {
      syscall_printf ("-1 [%d] = shmat ()", request.error_code ());
      UnmapViewOfFile (ptr);
      CloseHandle (hdl);
      delete sph_entry;
      set_errno (request.error_code ());
      return (void *) -1;
    }
  sph_entry->ptr = ptr;
  sph_entry->hdl = hdl;
  sph_entry->access = access;
  SLIST_LOCK ();
  SLIST_INSERT_HEAD (&sph_list, sph_entry, sph_next);
  SLIST_UNLOCK ();
  return ptr;
}

extern "C" int
shmctl (int shmid, int cmd, struct shmid_ds *buf)
{
  syscall_printf ("shmctl (shmid = %d, cmd = %d, buf = %p)",
		  shmid, cmd, buf);
  __try
    {
      client_request_shm request (shmid, cmd, buf);
      if (request.make_request () == -1 || request.retval () == -1)
	{
	  syscall_printf ("-1 [%d] = shmctl ()", request.error_code ());
	  set_errno (request.error_code ());
	  __leave;
	}
      return request.retval ();
    }
  __except (EFAULT) {}
  __endtry
  return -1;
}

extern "C" int
shmdt (const void *shmaddr)
{
  syscall_printf ("shmdt (shmaddr = %p)", shmaddr);
  shm_attached_list *sph_entry;
  /* Remove map from list... */
  SLIST_LOCK ();
  SLIST_FOREACH (sph_entry, &sph_list, sph_next)
    if (sph_entry->ptr == shmaddr)
      {
	SLIST_REMOVE (&sph_list, sph_entry, shm_attached_list, sph_next);
	break;
      }
  SLIST_UNLOCK ();
  if (!sph_entry)
    {
      syscall_printf ("-1 [%d] = shmdt ()", EINVAL);
      set_errno (EINVAL);
      return -1;
    }
  /* ...tell cygserver, which doesn't know about it if it has been restarted... */
  client_request_shm request (shmaddr);
  if (request.make_request () == -1 || request.retval () == -1)
    syscall_printf ("-1 [%d] = shmdt ()", request.error_code ());
  /* ...and unmap view. */
  UnmapViewOfFile (sph_entry->ptr);
  CloseHandle (sph_entry->hdl);
  delete sph_entry;
  return 0;
}

extern "C" int
shmget (key_t key, size_t size, int shmflg)
{
  syscall_printf ("shmget (key = %U, size = %d, shmflg = %y)",
		  key, size, shmflg);
  client_request_shm request (key, size, shmflg);
  if (request.make_request () == -1 || request.retval () == -1)
    {
      syscall_printf ("-1 [%d] = shmget ()", request.error_code ());
      set_errno (request.error_code ());
      return -1;
    }
  /* shmat gets a handle of its own. */
  if (request.objval ())
    CloseHandle (request.objval ());
  return request.retval ();
}
