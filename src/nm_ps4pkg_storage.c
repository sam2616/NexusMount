#include "nm_ps4pkg_storage.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>

bool p4m_storage_identity(const char *root, uint64_t *id_out) {
  if (!root || !id_out)
    return false;

  struct statfs fs;
  if (statfs(root, &fs) != 0)
    return false;

  uint64_t id;
  _Static_assert(sizeof(fs.f_fsid) == sizeof(id),
                 "filesystem identity ABI");
  memcpy(&id, &fs.f_fsid, sizeof(id));
  if (id == 0)
    return false;

  *id_out = id;
  return true;
}

bool p4m_storage_marker_append(char *marker, size_t marker_size,
                               uint64_t identity) {
  if (!marker || marker_size == 0)
    return false;

  size_t used = strnlen(marker, marker_size);
  if (used == marker_size)
    return false;

  int written = snprintf(marker + used, marker_size - used,
                         "fsid %016llx\n",
                         (unsigned long long)identity);
  return written >= 0 && (size_t)written < marker_size - used;
}

bool p4m_storage_marker_identity(const char *marker,
                                 uint64_t *identity_out) {
  if (!marker || !identity_out)
    return false;

  const char *line = strstr(marker, "\nfsid ");
  if (!line)
    return false;
  line += 6;

  errno = 0;
  char *end = NULL;
  unsigned long long value = strtoull(line, &end, 16);
  if (errno != 0 || end == line || end[0] != '\n' || end[1] != '\0')
    return false;

  *identity_out = (uint64_t)value;
  return true;
}

static const char *skip_drive(const char *marker) {
  if (strncmp(marker, "/mnt/", 5) != 0)
    return marker;
  const char *slash = strchr(marker + 5, '/');
  return slash ? slash : marker;
}

bool p4m_storage_marker_matches(const char *stored, const char *expected) {
  uint64_t stored_identity, expected_identity;
  if (!p4m_storage_marker_identity(stored, &stored_identity) ||
      !p4m_storage_marker_identity(expected, &expected_identity))
    return false;
  return stored_identity == expected_identity &&
         strcmp(skip_drive(stored), skip_drive(expected)) == 0;
}

bool p4m_storage_marker_source_for_root(const char *marker,
                                        const char *root, char *source_out,
                                        size_t source_size) {
  if (!marker || !root || !source_out || source_size == 0)
    return false;

  const char *newline = strchr(marker, '\n');
  if (!newline)
    return false;

  char source[4096];
  size_t source_length = (size_t)(newline - marker);
  if (source_length == 0 || source_length >= sizeof(source))
    return false;
  memcpy(source, marker, source_length);
  source[source_length] = '\0';

  const char *suffix = skip_drive(source);
  if (suffix == source)
    return false;

  int written = snprintf(source_out, source_size, "%s%s", root, suffix);
  return written >= 0 && (size_t)written < source_size;
}
