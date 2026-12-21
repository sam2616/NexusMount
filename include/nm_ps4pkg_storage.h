#ifndef NM_PS4PKG_STORAGE_H
#define NM_PS4PKG_STORAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool p4m_storage_identity(const char *root, char *identity_out,
                          size_t identity_size);
bool p4m_storage_marker_append(char *marker, size_t marker_size,
                               const char *identity);
bool p4m_storage_marker_identity(const char *marker, char *identity_out,
                                 size_t identity_size);
bool p4m_storage_marker_matches(const char *stored, const char *expected);
bool p4m_storage_marker_source_for_root(const char *marker,
                                        const char *root, char *source_out,
                                        size_t source_size);

#endif
