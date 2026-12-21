#include <stdio.h>
#include <string.h>

#include "nm_ps4pkg_storage.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void) {
    char old_marker[512] = "/mnt/usb0/ps4/CUSA00001\nnopatch\ndev /dev/da1p1\n";
    char new_marker[512] = "/mnt/usb1/ps4/CUSA00001\nnopatch\ndev /dev/da1p1\n";
    char mismatch[512] = "/mnt/usb1/ps4/CUSA00001\nnopatch\ndev /dev/da2p1\n";
    char legacy[512] = "/mnt/usb0/ps4/CUSA00001\nnopatch\n";
    char source[128];

    CHECK(p4m_storage_marker_matches(old_marker, new_marker));
    CHECK(!p4m_storage_marker_matches(old_marker, mismatch));
    CHECK(!p4m_storage_marker_matches(legacy, new_marker));
    CHECK(!p4m_storage_marker_matches(old_marker, legacy));

    CHECK(p4m_storage_marker_source_for_root(old_marker, "/mnt/usb7",
                                             source, sizeof(source)));
    CHECK(!strcmp(source, "/mnt/usb7/ps4/CUSA00001"));

    char appended[512] = "/mnt/usb2/ps4/CUSA00001\nnopatch\n";
    CHECK(p4m_storage_marker_append(appended, sizeof(appended),
                                    "/dev/da3p1"));
    char identity[128];
    CHECK(p4m_storage_marker_identity(appended, identity,
                                      sizeof(identity)));
    CHECK(!strcmp(identity, "/dev/da3p1"));

    printf("storage identity checks passed\n");
    return 0;
}
