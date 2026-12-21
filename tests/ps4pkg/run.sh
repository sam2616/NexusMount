#!/bin/bash
# Host tests of the PS4 PKG (ps4mount) modules; no console or SDK needed:  bash tests/ps4pkg/run.sh
#   CC=clang   compiler (default: cc)    SANITIZE=1  with ASan/UBSan
set -e
cd "$(dirname "$0")/../.."
B=${TMPDIR:-/tmp}/nm-ps4pkg-test
mkdir -p "$B"
CC=${CC:-cc}
FLAGS="-O1 -g -Wall -Wextra -D_GNU_SOURCE -Iinclude -Isrc -Itests/ps4pkg -I$B"
[ "${SANITIZE:-0}" = 1 ] && FLAGS="$FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all" \
    && export ASAN_OPTIONS=detect_leaks=0
# the generated headers are the ones of the build (static arrays)
make -s src/nm_ps4pkg_pdb_template.h src/nm_ps4pkg_page_data.h PS5_PAYLOAD_SDK="${PS5_PAYLOAD_SDK:-/nonexistent}" 2>/dev/null || true
[ -f src/nm_ps4pkg_pdb_template.h ] || { echo "run 'make src/nm_ps4pkg_pdb_template.h src/nm_ps4pkg_page_data.h' first"; exit 1; }
S=src/nm_ps4pkg_
echo "== unit";           $CC $FLAGS -o $B/unit tests/ps4pkg/unit.c ${S}build.c ${S}crypto.c ${S}pkg.c ${S}origin.c && $B/unit
echo "== firmware";       $CC $FLAGS -o $B/fw_sim tests/ps4pkg/fw_sim.c ${S}fw.c && $B/fw_sim
echo "== pkg index";      $CC $FLAGS -o $B/pkgindex tests/ps4pkg/pkgindex_test.c ${S}pkgindex.c ${S}pkg.c ${S}crypto.c && $B/pkgindex
echo "== add-on copies";  $CC $FLAGS -o $B/accopy tests/ps4pkg/accopy_test.c ${S}accopy.c && $B/accopy
echo "== klog repeats";   $CC $FLAGS -o $B/klogdup tests/ps4pkg/klogdup_test.c ${S}klogdup.c && $B/klogdup
echo "== log with times"; $CC $FLAGS -o $B/log tests/ps4pkg/log_test.c ${S}logts.c -lpthread && $B/log
echo "== storage identity"; $CC $FLAGS -o $B/storage tests/ps4pkg/storage_test.c src/nm_ps4pkg_storage.c && $B/storage
echo "== web panel";      $CC $FLAGS -o $B/http tests/ps4pkg/http_test.c tests/ps4pkg/stubs.c ${S}web.c ${S}build.c ${S}crypto.c -lpthread && $B/http
SQL=${SQLITE_INCLUDE:-}
if [ -n "$SQL" ]; then
echo "== system database"; $CC $FLAGS -I$SQL -DAPP_DB="\"$B/app.db\"" -o $B/db tests/ps4pkg/db_test.c ${S}db.c ${S}crypto.c -lsqlite3 && $B/db
else
echo "== system database: skipped (set SQLITE_INCLUDE to a dir with sqlite3.h and link libsqlite3)"
fi
