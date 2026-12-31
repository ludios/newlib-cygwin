/* dbm.c: Do databases of <ndbm.h> keep what was stored?

   newlib's dbm comes from the BSDs.  Such a file consists of pages, usually of
   4096 bytes.  Each key belongs to a bucket, which has a page of its own, and
   overflow pages after that one if its records need more room.  A record that
   doesn't fit on a page gets overflow pages for itself.

   glibc has no dbm.  */

#include "test.h"
#ifdef __CYGWIN__
#include <ndbm.h>
#include <sys/mman.h>

static DBM *
open_db (int flags)
{
  DBM *db = dbm_open ("test", flags, 0600);
  CHECK (db);
  return db;
}

static DBM *
create_db (void)
{
  return open_db (O_RDWR | O_CREAT | O_TRUNC);
}

static DBM *
reopen (DBM *db)
{
  dbm_close (db);
  return open_db (O_RDWR);
}

static datum
text (const char *s)
{
  return (datum) { (void *) s, strlen (s) };
}

/* Return a key, one of those that belong to that bucket if there are 4096.  If
   there are fewer, they share a bucket, too. */
static datum
key_in (unsigned bucket, int number)
{
  char *key = malloc (12);
  CHECK (key);
  for (int i = 0;; i++)
    {
      unsigned hash = 0;
      snprintf (key, 12, "%d", i);
      for (const char *p = key; *p; p++)
	{
	  hash = hash * 33 + *p;
	}
      if (hash % 4096 == bucket && number-- == 0)
	{
	  return text (key);
	}
    }
}

/* Return one of some keys that always share a bucket. */
static datum
neighbor (int number)
{
  static datum keys[10];
  if (!keys[number].dptr)
    {
      keys[number] = key_in (0, number);
    }
  return keys[number];
}

/* The numbers in the header of the file, which are big-endian */
enum { FILL_FACTOR = 13 };

/* Change the header of a closed database. */
static void
set_header (int field, uint32_t number)
{
  unsigned char bytes[] = { number >> 24, number >> 16, number >> 8, number };
  int fd = open ("test.db", O_WRONLY);
  CHECK (fd >= 0);
  CHECK (pwrite (fd, bytes, 4, field * 4) == 4);
  CHECK (close (fd) == 0);
}

/* Return a value of that size.  Each size has different contents. */
static datum
value (int size)
{
  static char *data;
  CHECK ((data = realloc (data, size + 1)));
  for (int i = 0; i < size; i++)
    {
      data[i] = size + i * 7 + i / 256;
    }
  return (datum) { data, size };
}

static void
store (DBM *db, datum key, int size)
{
  CHECK (dbm_store (db, key, value (size), DBM_REPLACE) == 0);
}

/* Return whether the database has the value (size) for this key. */
static bool
has (DBM *db, datum key, int size)
{
  datum found = dbm_fetch (db, key);
  return found.dptr && found.dsize == size
	 && memcmp (found.dptr, value (size).dptr, size) == 0;
}

/* Store values of these sizes, up to a 0, in the same bucket. */
static void
store_neighbors (DBM *db, const int *sizes)
{
  for (int i = 0; sizes[i]; i++)
    {
      store (db, neighbor (i), sizes[i]);
    }
}

static void
check_neighbors (DBM *db, const int *sizes)
{
  for (int i = 0; sizes[i]; i++)
    {
      CHECK (has (db, neighbor (i), sizes[i]));
    }
}

/*** Storing records ***/

FIX (replace_longer, 10, "a longer value is still there after dbm_close()")
{
  int sizes[] = { 500, 1700, 1700, 1500, 1500, 2000, 0 };
  DBM *db = create_db ();
  store_neighbors (db, sizes);
  db = reopen (db);
  store (db, neighbor (0), sizes[0] = 1000);
  check_neighbors (db, sizes);
  db = reopen (db);
  check_neighbors (db, sizes);
}

FIX (replace_beside_big, 10, "a longer value doesn't damage a big one")
{
  int sizes[] = { 500, 1700, 1700, 5000, 700, 0 };
  DBM *db = create_db ();
  store_neighbors (db, sizes);
  store (db, neighbor (0), sizes[0] = 1000);
  check_neighbors (db, sizes);
}

FIX (replace_big, 10, "a small value can replace a big one")
{
  DBM *db = create_db ();
  store (db, text ("key"), 6000);
  store (db, text ("key"), 5);
  CHECK (has (db, text ("key"), 5));
  CHECK (dbm_firstkey (db).dsize == 3);
}

FIX (exact_size, 10, "records can fill pages exactly")
{
  /* what a page can hold of a big record */
  int room = 4096 - 7 * sizeof (short);
  int key_sizes[] = { 0, 1, room - 1, room, room + 1, 2 * room };
  char *name = calloc (2, room);
  DBM *db = create_db ();
  for (int i = 0; i < 6; i++)
    {
      datum key = { name, key_sizes[i] };
      for (int size = 0; size < 2 * room; size++)
	{
	  if (size == 0 || (key.dsize + size + 2) % room < 5)
	    {
	      store (db, key, size);
	      CHECK (has (db, key, size));
	      CHECK (dbm_firstkey (db).dsize == key.dsize);
	    }
	}
      CHECK (dbm_delete (db, key) == 0);
      CHECK (!dbm_firstkey (db).dptr);
    }
}

FIX (reuse_last_page, 30, "a big record can use all pages of another one")
{
  /* It needs 2056 overflow pages, but the first group of them has 2047. */
  int size = 8400000;
  DBM *db = create_db ();
  for (int i = 0; i < 2; i++)
    {
      store (db, text ("key"), size);
      CHECK (has (db, text ("key"), size));
      CHECK (dbm_delete (db, text ("key")) == 0);
    }
}

/*** Finding records ***/

FIX (key_before_hole, 10, "dbm_fetch() doesn't read beyond the end of a key")
{
  size_t hole = 65536;
  char *memory = mmap (NULL, 2 * hole, PROT_READ | PROT_WRITE,
		       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  CHECK (memory != MAP_FAILED);
  CHECK (mprotect (memory + hole, hole, PROT_NONE) == 0);
  DBM *db = create_db ();
  store (db, (datum) { calloc (1, 10000), 10000 }, 1);
  /* Some of these have the same hash as the key in the database. */
  for (int size = 5000; size < 5010; size++)
    {
      CHECK (!dbm_fetch (db, (datum) { memory + hole - size, size }).dptr);
    }
}

FIX (same_number, 30, "a bucket isn't taken for an overflow page")
{
  char number[12];
  dbm_close (create_db ());
  set_header (FILL_FACTOR, 1);
  DBM *db = open_db (O_RDWR);
  store (db, neighbor (0), 1);
  /* The number of its first overflow page is 2050, because that's how these are
     counted. */
  store (db, neighbor (1), 9000);
  for (int i = 0; i < 4200; i++)
    {
      snprintf (number, sizeof number, "a%d", i);
      store (db, text (number), 1);
    }
  /* Now, there are more than 2050 buckets.  The cache has 16 pages.  Try to
     let bucket 2050 replace the overflow page, but not the one before it. */
  for (int others = 0; others < 16; others++)
    {
      db = reopen (db);
      CHECK (has (db, neighbor (1), 9000));
      CHECK (has (db, neighbor (0), 1));
      for (int i = 0; i < others; i++)
	{
	  dbm_fetch (db, key_in (i + 1, 0));
	}
      dbm_fetch (db, key_in (2050, 0));
      CHECK (has (db, neighbor (1), 9000));
    }
}

#endif
