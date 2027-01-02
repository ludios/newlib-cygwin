/* users.c: Do getpwnam(), getgrgid() etc. find the right users and groups?

   On Cygwin, they ask /etc/passwd and /etc/group first, if these exist, then
   Windows, or cygserver, which asks Windows. */

#include "test.h"
#include <alloca.h>
#include <grp.h>
#include <pwd.h>

/* Fill the stack with something that looks like the begin of a SID. */
static void __attribute__ ((noinline))
fill_stack (void)
{
  enum { SIZE = 60000 };
  volatile char *stack = alloca (SIZE);
  for (int i = 0; i < SIZE; i++)
    {
      stack[i] = 1;
    }
}

static bool
user_exists (const char *name)
{
  fill_stack ();
  return getpwnam (name);
}

static bool
group_exists (const char *name)
{
  fill_stack ();
  return getgrnam (name);
}

/* Cygwin calls the user DOMAIN+User(5) if it doesn't know their name, and
   has some special groups, some of which only exist for some users. */
FIX (made_up_names, 30, "Made-up names of users and groups don't exist")
{
  char host[256], name[300];
  CHECK (gethostname (host, sizeof host) == 0);
  for (size_t i = 0; i <= strlen (host); i++)
    {
      snprintf (name, sizeof name, "%.*s+User(5)", (int) i, host);
      CHECK (!user_exists (name));
    }
  CHECK (!user_exists ("WORKGROUP+User(5)"));
  getpwnam ("CurrentSession");
  CHECK (!group_exists ("AzureAD+Group"));
  CHECK (!group_exists ("IIS APPPOOL+Group"));
}

FIX (special_ids, 30, "Ids that only some users have don't crash others")
{
  for (int id = 0xffe; id <= 0x1004; id++)
    {
      struct passwd *user = getpwuid (id);
      struct group *group = getgrgid (id);
      CHECK (!user || *user->pw_name);
      CHECK (!group || *group->gr_name);
    }
}
