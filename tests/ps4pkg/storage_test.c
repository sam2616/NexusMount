#include <stdio.h>
#include <string.h>

#include "nm_ps4pkg_storage.h"

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void) {
    char old_marker[512] = "/mnt/usb0/ps4/CUSA00001\nnopatch\nfsid 1122334455667788\n";
    char new_marker[512] = "/mnt/usb1/ps4/CUSA00001\nnopatch\nfsid 1122334455667788\n";
    char mismatch[512] = "/mnt/usb1/ps4/CUSA00001\nnopatch\nfsid 8877665544332211\n";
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
                                    0x0123456789abcdefULL));
    uint64_t identity = 0;
    CHECK(p4m_storage_marker_identity(appended, &identity));
    CHECK(identity == 0x0123456789abcdefULL);

    printf("storage identity checks passed\n");
    return 0;
}
