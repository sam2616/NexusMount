#include "nm_ps4pkg_storage.h"

#include <stdio.h>
#include <string.h>
#include <sys/mount.h>

bool p4m_storage_identity(const char *root, char *identity_out,
                          size_t identity_size) {
  if (!root || !identity_out || identity_size == 0)
    return false;

  struct statfs fs;
  if (statfs(root, &fs) != 0)
    return false;

  const char *source = fs.f_mntfromname;
  if (!source[0] || !strcmp(source, "none") ||
      strncmp(source, "/dev/", 5) != 0)
    return false;

  int written = snprintf(identity_out, identity_size, "%s", source);
  return written >= 0 && (size_t)written < identity_size;
}

bool p4m_storage_marker_append(char *marker, size_t marker_size,
                               const char *identity) {
  if (!marker || marker_size == 0 || !identity || !identity[0])
    return false;

  size_t used = strnlen(marker, marker_size);
  if (used == marker_size)
    return false;

  int written = snprintf(marker + used, marker_size - used,
                         "dev %s\n", identity);
  return written >= 0 && (size_t)written < marker_size - used;
}

bool p4m_storage_marker_identity(const char *marker, char *identity_out,
                                 size_t identity_size) {
  if (!marker || !identity_out || identity_size == 0)
    return false;

  const char *line = strstr(marker, "\ndev ");
  if (!line)
    return false;
  line += 5;
  const char *end = strchr(line, '\n');
  if (!end || end[1] != '\0')
    return false;

  size_t length = (size_t)(end - line);
  if (length == 0 || length >= identity_size)
    return false;
  memcpy(identity_out, line, length);
  identity_out[length] = '\0';
  return true;
}

static const char *skip_drive(const char *marker) {
  if (strncmp(marker, "/mnt/", 5) != 0)
    return marker;
  const char *slash = strchr(marker + 5, '/');
  return slash ? slash : marker;
}

bool p4m_storage_marker_matches(const char *stored, const char *expected) {
  char stored_identity[128], expected_identity[128];
  if (!p4m_storage_marker_identity(stored, stored_identity,
                                   sizeof(stored_identity)) ||
      !p4m_storage_marker_identity(expected, expected_identity,
                                   sizeof(expected_identity)))
    return false;
  return !strcmp(stored_identity, expected_identity) &&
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
