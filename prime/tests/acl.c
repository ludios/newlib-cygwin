/* acl.c: Do permissions and ACLs mean the same to Windows as to POSIX?

   Cygwin stores them as an ACL of Windows, whose entries can also deny
   something.  Windows looks at them one by one until it knows enough, and it
   knows all groups of a user, while in POSIX only one entry counts, if there
   is one for this user. */

#include "test.h"

#ifdef __CYGWIN__
#include <grp.h>
#include <pwd.h>
#include <sddl.h>
#include <acl/libacl.h>
#include <cygwin/acl.h>
#include <sys/acl.h>

enum { GUEST = 0x30000 + 501, ADMINISTRATORS = 544, USERS = 545, GUESTS = 546 };

static void
make_file (const char *path, mode_t mode)
{
  aclent_t entries[] = { { USER_OBJ, -1, mode >> 6 },
			 { GROUP_OBJ, -1, mode >> 3 & 7 },
			 { OTHER_OBJ, -1, mode & 7 } };
  CHECK (close (open (path, O_CREAT | O_EXCL | O_RDWR, mode)) == 0);
  /* Remove what it has inherited, if this directory has a default ACL. */
  CHECK (acl (path, SETACL, 3, entries) == 0);
}

static mode_t
mode_of (const char *path)
{
  struct stat s;
  CHECK (stat (path, &s) == 0);
  return s.st_mode & 07777;
}

/* ---- What Windows thinks ---- */

static PSID
find_sid (const char *text)
{
  PSID sid;
  CHECK (text && (text = strstr (text, "S-1-")));
  CHECK (ConvertStringSidToSidA (text, &sid));
  return sid;
}

static PSID
user_sid (uid_t uid)
{
  struct passwd *user = getpwuid (uid);
  return find_sid (user ? user->pw_gecos : NULL);
}

static PSID
group_sid (gid_t gid)
{
  struct group *group = getgrgid (gid);
  return find_sid (group ? group->gr_passwd : NULL);
}

/* Return the DACL of a file, until the next call. */
static PSECURITY_DESCRIPTOR
read_dacl (const char *path)
{
  static DWORD buffer[65536 / sizeof (DWORD)];
  DWORD size;
  CHECK (GetFileSecurityA (path, DACL_SECURITY_INFORMATION, buffer,
			   sizeof buffer, &size));
  return buffer;
}

/* Return what a DACL allows somebody who has these SIDs: a sum of 4 (read),
   2 (write) and 1 (execute), as in a mode. */
static int
allowed (PSECURITY_DESCRIPTOR sd, PSID sids[], int count)
{
  DWORD allowed = 0, denied = 0;
  BOOL exists, unused;
  ACL *dacl;
  CHECK (GetSecurityDescriptorDacl (sd, &exists, &dacl, &unused));
  CHECK (exists && dacl);
  for (int i = 0; i < dacl->AceCount; i++)
    {
      ACCESS_ALLOWED_ACE *ace;
      bool found = false;
      CHECK (GetAce (dacl, i, (void **) &ace));
      for (int j = 0; j < count; j++)
	{
	  found = found || EqualSid (&ace->SidStart, sids[j]);
	}
      if (!found || ace->Header.AceFlags & INHERIT_ONLY_ACE)
	{
	  continue;
	}
      if (ace->Header.AceType == ACCESS_ALLOWED_ACE_TYPE)
	{
	  allowed |= ace->Mask & ~denied;
	}
      else
	{
	  CHECK (ace->Header.AceType == ACCESS_DENIED_ACE_TYPE);
	  denied |= ace->Mask & ~allowed;
	}
    }
  return (allowed & FILE_READ_DATA ? 4 : 0)
	 | (allowed & FILE_WRITE_DATA ? 2 : 0)
	 | (allowed & FILE_EXECUTE ? 1 : 0);
}

/* The SIDs of everybody who is in an ACL here */
static PSID self, guest, owning_group, guests, everyone;

static void
find_sids (void)
{
  if (!getpwuid (GUEST))
    {
      SKIP ("There is no user Guest");
    }
  self = user_sid (getuid ());
  guest = user_sid (GUEST);
  owning_group = group_sid (getgid ());
  guests = group_sid (GUESTS);
  everyone = find_sid ("S-1-1-0");
}

/* An ACL with one more user and one more group */
struct permissions
{
  int owner, user, owning_group, group, mask, other;
};

static int
random_permissions (void)
{
  return rand () >> 8 & 7;
}

static struct permissions
random_acl (void)
{
  return (struct permissions) { random_permissions (), random_permissions (),
				random_permissions (), random_permissions (),
				random_permissions (), random_permissions () };
}

static void
fail (const struct permissions *p, const char *who, int actual, int expected)
{
  fprintf (stderr, "        u::%d,u:user:%d,g::%d,g:group:%d,m::%d,o::%d: "
	   "Windows lets %s do %d instead of %d\n", p->owner, p->user,
	   p->owning_group, p->group, p->mask, p->other, who, actual, expected);
  _exit (FAILED);
}

/* Check whether everybody may do with a file what such an ACL says.
   sd: has the DACL of the file
   owner, user: who the owner and the additional user are */
static void
check_allowed (PSECURITY_DESCRIPTOR sd, struct permissions p, PSID owner,
	       PSID user)
{
  const struct
  {
    const char *name;
    PSID sids[4];
    int count, expected;
  } whos[] = {
    { "the owner", { owner, everyone }, 2, p.owner },
    { "the owner", { owner, everyone, owning_group }, 3, p.owner },
    { "the owner", { owner, everyone, owning_group, guests }, 4, p.owner },
    { "the user", { user, everyone }, 2, p.user & p.mask },
    { "the user", { user, everyone, owning_group }, 3, p.user & p.mask },
    { "the user", { user, everyone, guests }, 3, p.user & p.mask },
    { "the user", { user, everyone, owning_group, guests }, 4,
      p.user & p.mask },
    { "the owning group", { owning_group, everyone }, 2,
      p.owning_group & p.mask },
    { "the group", { guests, everyone }, 2, p.group & p.mask },
    { "others", { everyone }, 1, p.other },
  };
  for (size_t i = 0; i < sizeof whos / sizeof *whos; i++)
    {
      if (user == owner && strcmp (whos[i].name, "the user") == 0)
	{
	  continue;
	}
      int actual = allowed (sd, (PSID *) whos[i].sids, whos[i].count);
      if (actual != whos[i].expected)
	{
	  fail (&p, whos[i].name, actual, whos[i].expected);
	}
    }
}

/* Write the entries of such an ACL.
   type: 0 or ACL_DEFAULT */
static void
fill_entries (aclent_t entries[6], int type, struct permissions p, uid_t user)
{
  const aclent_t new[] = {
    { type | USER_OBJ, -1, p.owner },
    { type | USER, user, p.user },
    { type | GROUP_OBJ, -1, p.owning_group },
    { type | GROUP, GUESTS, p.group },
    { type | CLASS_OBJ, -1, p.mask },
    { type | OTHER_OBJ, -1, p.other },
  };
  memcpy (entries, new, sizeof new);
}

/* The ACL of a file */
struct list
{
  aclent_t entries[100];
  int count;
};

static struct list
read_acl (const char *path)
{
  struct list list;
  list.count = acl (path, GETACL, 100, list.entries);
  CHECK (list.count >= 3);
  return list;
}

/* Return the permissions of an entry, or -1 if there is none.
   id: -1 if it doesn't matter */
static int
find_entry (const struct list *list, int type, id_t id)
{
  int found = -1;
  for (int i = 0; i < list->count; i++)
    {
      const aclent_t *e = &list->entries[i];
      if (e->a_type == type && (id == (id_t) -1 || e->a_id == id))
	{
	  CHECK (found == -1);
	  found = e->a_perm;
	}
    }
  return found;
}

/* The same for a file */
static int
entry_of (const char *path, int type, id_t id)
{
  struct list list = read_acl (path);
  return find_entry (&list, type, id);
}

static void
check_entries (const char *path, int type, struct permissions p, uid_t user)
{
  struct list list = read_acl (path);
  CHECK (find_entry (&list, type | USER_OBJ, -1) == p.owner);
  CHECK (find_entry (&list, type | USER, user) == p.user);
  CHECK (find_entry (&list, type | GROUP_OBJ, -1) == p.owning_group);
  CHECK (find_entry (&list, type | GROUP, GUESTS) == p.group);
  CHECK (find_entry (&list, type | CLASS_OBJ, -1) == p.mask);
  CHECK (find_entry (&list, type | OTHER_OBJ, -1) == p.other);
}

/* ---- Permissions ---- */

TEST (modes, 30, "Each mode means the same to Windows")
{
  find_sids ();
  make_file ("file", 0600);
  for (int mode = 0; mode <= 0777; mode++)
    {
      PSID sids[] = { self, everyone, owning_group };
      CHECK (chmod ("file", mode) == 0);
      CHECK (mode_of ("file") == (mode_t) mode);
      PSECURITY_DESCRIPTOR sd = read_dacl ("file");
      CHECK (allowed (sd, sids, 3) == mode >> 6);
      CHECK (allowed (sd, sids + 1, 2) == (mode >> 3 & 7));
      CHECK (allowed (sd, sids + 1, 1) == (mode & 7));
    }
}

/* Change the ACL of a file in which this user has an entry, too. */
static void
change_acl (uid_t uid)
{
  find_sids ();
  PSID user = uid == GUEST ? guest : self;
  make_file ("file", 0600);
  for (int i = 0; i < 200; i++)
    {
      aclent_t entries[6];
      struct permissions p = random_acl ();
      fill_entries (entries, 0, p, uid);
      CHECK (acl ("file", SETACL, 6, entries) == 0);
      check_entries ("file", 0, p, uid);
      check_allowed (read_dacl ("file"), p, self, user);

      CHECK (mode_of ("file") == (mode_t) (p.owner << 6 | p.mask << 3
					   | p.other));
      p.owner = random_permissions ();
      p.mask = random_permissions ();
      p.other = random_permissions ();
      CHECK (chmod ("file", p.owner << 6 | p.mask << 3 | p.other) == 0);
      check_entries ("file", 0, p, uid);
      check_allowed (read_dacl ("file"), p, self, user);
    }
}

FIX (entries, 60, "An entry for a user decides alone what they may do")
{
  change_acl (GUEST);
}

FIX (entry_of_owner, 60, "Another entry for the owner doesn't matter")
{
  change_acl (getuid ());
}

FIX (entry_of_owning_group, 30, "The mask also limits one for the owning group")
{
  aclent_t entries[] = {
    { USER_OBJ, -1, 7 }, { GROUP_OBJ, -1, 4 }, { GROUP, getgid (), 7 },
    { CLASS_OBJ, -1, 5 }, { OTHER_OBJ, -1, 0 },
  };
  find_sids ();
  PSID sids[] = { owning_group, everyone };
  make_file ("file", 0600);
  CHECK (acl ("file", SETACL, 5, entries) == 0);
  CHECK (allowed (read_dacl ("file"), sids, 2) == 5);
}

/* Make a directory with a default ACL, in which this user has an entry, too. */
static struct permissions
make_directory (uid_t user)
{
  aclent_t entries[9] = { { USER_OBJ, -1, 7 }, { GROUP_OBJ, -1, 0 },
			  { OTHER_OBJ, -1, 0 } };
  struct permissions p = random_acl ();
  fill_entries (entries + 3, ACL_DEFAULT, p, user);
  CHECK (mkdir ("directory", 0700) == 0);
  CHECK (acl ("directory", SETACL, 9, entries) == 0);
  check_entries ("directory", ACL_DEFAULT, p, user);
  return p;
}

static void
create_files (uid_t user)
{
  find_sids ();
  umask (0);
  for (int i = 0; i < 200; i++)
    {
      struct permissions p = make_directory (user);
      /* Windows programs just let it inherit the entries. */
      HANDLE file = CreateFileA ("directory\\windows", GENERIC_WRITE, 0, NULL,
				 CREATE_NEW, 0, NULL);
      CHECK (file != INVALID_HANDLE_VALUE && CloseHandle (file));
      CHECK (close (creat ("directory/cygwin", 0777)) == 0);
      CHECK (chdir ("directory") == 0);
      for (int j = 0; j < 2; j++)
	{
	  const char *path = j ? "windows" : "cygwin";
	  check_entries (path, 0, p, user);
	  check_allowed (read_dacl (path), p, self,
			 user == GUEST ? guest : self);
	  CHECK (unlink (path) == 0);
	}
      CHECK (chdir ("..") == 0 && rmdir ("directory") == 0);
    }
}

FIX (default_entries, 60, "An entry for a user in a default ACL works, too")
{
  create_files (GUEST);
}

FIX (default_entry_of_owner, 60, "So does one for the owner of the directory")
{
  create_files (getuid ());
}

/* This asks Windows which DACL a file would get if Guest created it. */
FIX (default_entry_of_creator, 60, "It doesn't restrict files that they create")
{
  GENERIC_MAPPING mapping = { FILE_GENERIC_READ, FILE_GENERIC_WRITE,
			      FILE_GENERIC_EXECUTE, FILE_ALL_ACCESS };
  SECURITY_DESCRIPTOR creator;
  PSECURITY_DESCRIPTOR file;
  find_sids ();
  CHECK (InitializeSecurityDescriptor (&creator, SECURITY_DESCRIPTOR_REVISION));
  CHECK (SetSecurityDescriptorOwner (&creator, guest, FALSE));
  CHECK (SetSecurityDescriptorGroup (&creator, owning_group, FALSE));
  for (int i = 0; i < 200; i++)
    {
      struct permissions p = make_directory (GUEST);
      CHECK (CreatePrivateObjectSecurityEx (read_dacl ("directory"), &creator,
					    &file, NULL, FALSE,
					    SEF_DACL_AUTO_INHERIT
					    | SEF_AVOID_OWNER_CHECK
					    | SEF_AVOID_PRIVILEGE_CHECK,
					    NULL, &mapping));
      check_allowed (file, p, guest, guest);
      CHECK (DestroyPrivateObjectSecurity (&file));
      CHECK (rmdir ("directory") == 0);
    }
}

/* ---- ACLs that Windows programs make ---- */

/* Replace the DACL of a file, which can be NULL. */
static void
set_dacl (const char *path, ACL *dacl)
{
  SECURITY_DESCRIPTOR sd;
  CHECK (InitializeSecurityDescriptor (&sd, SECURITY_DESCRIPTOR_REVISION));
  CHECK (SetSecurityDescriptorDacl (&sd, TRUE, dacl, FALSE));
  CHECK (SetFileSecurityA (path, DACL_SECURITY_INFORMATION
				 | PROTECTED_DACL_SECURITY_INFORMATION, &sd));
}

static void
check_base_entries (const char *path, int expected)
{
  CHECK (entry_of (path, USER_OBJ, -1) == expected);
  CHECK (entry_of (path, GROUP_OBJ, -1) == expected);
  CHECK (entry_of (path, OTHER_OBJ, -1) == expected);
}

FIX (empty_dacl, 30, "Nobody may use a file whose DACL is empty")
{
  ACL empty;
  make_file ("file", 0600);
  CHECK (InitializeAcl (&empty, sizeof empty, ACL_REVISION));
  set_dacl ("file", &empty);
  check_base_entries ("file", 0);
  CHECK (mode_of ("file") == 0);
  /* It needs the privileges of an administrator to open such a file. */
  if (chown ("file", -1, USERS) == 0)
    {
      CHECK (mode_of ("file") == 0);
    }
}

FIX (no_dacl, 30, "Everybody may use a file that has no DACL")
{
  make_file ("file", 0600);
  set_dacl ("file", NULL);
  check_base_entries ("file", 7);
  CHECK (mode_of ("file") == 0777);
}

/* That happens to what SYSTEM and administrators create in a directory where
   both they and CREATOR OWNER have inheritable entries, e.g. C:\ProgramData. */
FIX (two_entries_of_owner, 30, "chmod() works if a group owns a file, twice")
{
  union
  {
    ACL header;
    char buffer[500];
  } dacl;
  make_file ("file", 0600);
  if (chown ("file", ADMINISTRATORS, USERS) != 0)
    {
      SKIP ("Only an administrator can do that");
    }
  PSID administrators = group_sid (ADMINISTRATORS);
  CHECK (InitializeAcl (&dacl.header, sizeof dacl, ACL_REVISION));
  /* Windows removes the second one if they are the same. */
  CHECK (AddAccessAllowedAce (&dacl.header, ACL_REVISION, FILE_ALL_ACCESS,
			      administrators));
  CHECK (AddAccessAllowedAce (&dacl.header, ACL_REVISION, FILE_GENERIC_READ,
			      administrators));
  CHECK (AddAccessAllowedAce (&dacl.header, ACL_REVISION, FILE_ALL_ACCESS,
			      user_sid (getuid ())));
  set_dacl ("file", &dacl.header);
  CHECK (entry_of ("file", USER, ADMINISTRATORS) == -1);
  CHECK (entry_of ("file", GROUP, ADMINISTRATORS) == 4);
  CHECK (chmod ("file", 0640) == 0);
  CHECK (mode_of ("file") == 0640);
}

/* ---- Text ---- */

/* Return the text of an ACL with so many entries. */
static char *
make_text (int count)
{
  char *text = malloc (count * 7 + 1), *end = text;
  CHECK (text);
  *text = 0;
  for (int i = 0; i < count; i++)
    {
      end = stpcpy (end, i ? ",u::rwx" : "u::rwx");
    }
  return text;
}

static void *
read_long_text (void *unused UNUSED)
{
  acl_t acl = acl_from_text (make_text (MAX_ACL_ENTRIES));
  CHECK (acl && acl_entries (acl) == MAX_ACL_ENTRIES);
  CHECK (!acl_from_text (make_text (MAX_ACL_ENTRIES + 1)) && errno == ENOMEM);
  CHECK (!acl_from_text (make_text (9000)) && errno == ENOMEM);
  return NULL;
}

/* In a new thread, nothing that Cygwin needs follows the buffer. */
FIX (long_text, 30, "acl_from_text() refuses a text with too many entries")
{
  read_long_text (NULL);
  CHECK (ends (start_thread (read_long_text, NULL), 20000));
}

FIX (incomplete_text, 30, "acl_from_text() refuses incomplete entries")
{
  static const char *const texts[] = { "u::rwx,o::---,g:", "u::rwx,o::---,g" };
  for (size_t i = 0; i < sizeof texts / sizeof *texts; i++)
    {
      CHECK (acl_from_text ("u::rwx,o::---,g::rwx"));
      CHECK (!acl_from_text (texts[i]) && errno == EINVAL);
    }
  CHECK (acl_from_text ("u::rwx,g::r-x,o::---,u:18:rwx"));
  CHECK (!acl_from_text ("u::rwx,g::r-x,o::---,u:18") && errno == EINVAL);
}

/* ---- setfacl ---- */

static void
run (const char *command)
{
  CHECK (system (command) == 0);
}

FIX (setfacl_deletes_nothing, 30, "setfacl -x and -m can delete nothing")
{
  find_sids ();
  make_file ("file", 0640);
  run ("setfacl -x u:197109 -m g:546:r-- file");
  CHECK (entry_of ("file", USER, GUEST) == -1);
  CHECK (entry_of ("file", GROUP, GUESTS) == 4);
  CHECK (entry_of ("file", CLASS_OBJ, -1) == 4);
}

FIX (setfacl_replaces, 30, "setfacl -x and -m can replace an entry")
{
  find_sids ();
  make_file ("file", 0640);
  run ("setfacl -m u:197109:rw- file");
  run ("setfacl -x u:197109 -m g:546:r-- file");
  CHECK (entry_of ("file", USER, GUEST) == -1);
  CHECK (entry_of ("file", GROUP, GUESTS) == 4);
  CHECK (entry_of ("file", OTHER_OBJ, -1) == 0);
}

FIX (setfacl_deletes_mask, 30, "setfacl -b gives the group no new permissions")
{
  make_file ("file", 0670);
  run ("setfacl -m g:546:rwx file && chmod 600 file && setfacl -b file");
  CHECK (entry_of ("file", GROUP, GUESTS) == -1);
  CHECK (mode_of ("file") == 0600);

  CHECK (mkdir ("directory", 0700) == 0);
  run ("setfacl -m d:g::rwx,d:g:546:rwx,d:m::r-x directory");
  run ("setfacl -b directory");
  CHECK (entry_of ("directory", DEF_GROUP, GUESTS) == -1);
  CHECK (entry_of ("directory", DEF_GROUP_OBJ, -1) == 5);
}

FIX (setfacl_keeps_mask, 30, "setfacl -m d:u:USER keeps what chmod has removed")
{
  CHECK (mkdir ("directory", 0700) == 0);
  run ("setfacl -m g:546:rwx directory && chmod 700 directory");
  run ("setfacl -m d:u:197109:rwx,d:m::r-x directory");
  CHECK (entry_of ("directory", CLASS_OBJ, -1) == 0);
  run ("setfacl -m u:197109:r-- directory");
  CHECK (entry_of ("directory", CLASS_OBJ, -1) == 7);
  CHECK (entry_of ("directory", DEF_CLASS_OBJ, -1) == 5);
}
#endif
