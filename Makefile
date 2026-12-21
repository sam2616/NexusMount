PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk

VERSION_TAG := $(shell git describe --abbrev=6 --dirty --always --tags 2>/dev/null || echo unknown)
BUILD_TIME := $(shell date -u +%Y-%m-%dT%H:%M:%SZ)

# Compiler and dependency flags
HOMEBREW_ROOT := $(PS5_PAYLOAD_SDK)/target/user/homebrew
JSON_C_PREFIX := $(CURDIR)/.deps/json-c
JSON_C_LIB := $(JSON_C_PREFIX)/lib/libjson-c.a
JSON_C_OBJS := src/nm_api_service.o src/nm_appdb.o src/nm_gameinfo.o src/nm_pkg.o src/nm_config_file.o
HOMEBREW_CFLAGS := -I$(JSON_C_PREFIX)/include -I$(HOMEBREW_ROOT)/include
MHD_LIB := $(HOMEBREW_ROOT)/lib/libmicrohttpd.a
PNG_LIB := $(HOMEBREW_ROOT)/lib/libpng16.a
JPEG_LIB := $(HOMEBREW_ROOT)/lib/libturbojpeg.a
ZLIB_LIB := $(HOMEBREW_ROOT)/lib/libz.a
SMB_LIB := $(HOMEBREW_ROOT)/lib/libsmb2.a
CFLAGS := -O3 -flto=thin -DNDEBUG -ffunction-sections -fdata-sections -Wall -Wextra -Wstrict-prototypes -Wmissing-prototypes -Werror=strict-prototypes -Werror=missing-prototypes -D_BSD_SOURCE -std=gnu11 -Iinclude -Isrc
CFLAGS += -DNEXUSMOUNT_VERSION=\"$(VERSION_TAG)\"
CFLAGS += -DSM_VFS_ENABLED
CFLAGS += -I$(JSON_C_PREFIX)/include

# Linker
LDFLAGS := -flto=thin -Wl,--gc-sections

# Libraries
LIBS := -lSceNotification -lSceSystemService -lSceUserService -lSceAppInstUtil -lSceNet -lSceSsl -lSceHttp -lSceIpmi -lsqlite3 $(JSON_C_LIB) $(MHD_LIB) $(PNG_LIB) $(JPEG_LIB) $(ZLIB_LIB) $(SMB_LIB) -lpthread -lm
PS5_SCE_STUBS_DIR ?= $(PS5_PAYLOAD_SDK)/src/sce_stubs
KERNEL_SYS_STUB_SO := src/libkernel_sys_ext.so
KERNEL_SYS_STUB_SRCS := $(PS5_SCE_STUBS_DIR)/libkernel_sys.c src/libkernel_sys_ext.c

ASSET_SRCS := src/notify_icon_asset.c src/config_ini_example_asset.c src/web_index_asset.c
ASSET_SRCS += src/shell_icon_param_asset.c
SRCS := src/main.c $(wildcard src/nm_*.c) $(ASSET_SRCS)
ASM_SRCS := src/nm_shellcore_bridge.S
OBJS := $(SRCS:.c=.o) $(ASM_SRCS:.S=.o)
HEADERS := $(wildcard include/*.h)
L10N_CATALOGS := $(wildcard include/lang/*.inc)

# Targets
all: nexusmount.elf

.PHONY: json-c
json-c: $(JSON_C_LIB)

# Validate SDK/options and installed headers; cache hits leave the archive intact.
$(JSON_C_LIB): FORCE tools/build_ps5_json_c.py patches/json-c-0.19-release-free.patch
	env -u MAKEFLAGS -u MFLAGS python3 tools/build_ps5_json_c.py --prefix "$(JSON_C_PREFIX)" --sdk "$(PS5_PAYLOAD_SDK)"

$(JSON_C_OBJS): $(JSON_C_LIB)

usb-info.elf: tools/usb_info.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< -lSceNotification
	$(PS5_PAYLOAD_SDK)/bin/prospero-strip --strip-all $@

# Build Daemon
nexusmount.elf: $(OBJS) $(KERNEL_SYS_STUB_SO) $(JSON_C_LIB)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS) $(KERNEL_SYS_STUB_SO) $(LIBS)
	$(PS5_PAYLOAD_SDK)/bin/prospero-strip --strip-all $@

$(KERNEL_SYS_STUB_SO): $(KERNEL_SYS_STUB_SRCS)
	test -f "$(PS5_SCE_STUBS_DIR)/libkernel_sys.c"
	$(CC) -shared -Wl,-soname=libkernel_sys.sprx -o $@ $^

src/notify_icon_asset.c: nm_icon.png
	xxd -i $< > $@

src/config_ini_example_asset.c: config.ini.example
	xxd -i $< > $@

src/web_index_asset.c: web/index.html
	xxd -i $< > $@

src/shell_icon_param_asset.c: assets/shell_icon_param.json
	xxd -i $< > $@

# PS4 PKG from USB (ps4mount code): embedded panel pages and PlayGo record templates.
PS4PKG_PAGE_HDR := src/nm_ps4pkg_page_data.h
PS4PKG_PDB_HDR := src/nm_ps4pkg_pdb_template.h

$(PS4PKG_PAGE_HDR): web/ps4pkg/index.html web/ps4pkg/legacy.html
	{ (cd web/ps4pkg && xxd -i -n index_html index.html); (cd web/ps4pkg && xxd -i -n legacy_html legacy.html); } | sed 's/^unsigned/static const unsigned/' > $@

$(PS4PKG_PDB_HDR): assets/ps4pkg/pdb_app_template.bin assets/ps4pkg/pdb_patch_template.bin assets/ps4pkg/pdb_addcont_template.bin
	{ (cd assets/ps4pkg && xxd -i -n k_pdb_template pdb_app_template.bin); \
	  (cd assets/ps4pkg && xxd -i -n k_pdb_patch_template pdb_patch_template.bin); \
	  (cd assets/ps4pkg && xxd -i -n k_pdb_addcont_template pdb_addcont_template.bin); } | sed 's/^unsigned/static const unsigned/' > $@

src/nm_ps4pkg_web.o: $(PS4PKG_PAGE_HDR)
src/nm_ps4pkg_build.o: $(PS4PKG_PDB_HDR)

src/nm_api_service.o src/nm_icon_thumb.o src/nm_gameinfo.o src/nm_pkg.o: CFLAGS += $(HOMEBREW_CFLAGS)
src/nm_smb.o src/nm_vfs.o: CFLAGS += $(HOMEBREW_CFLAGS)
src/main.o src/nm_image_index.o: CFLAGS += -DNEXUSMOUNT_BUILD_TIME=\"$(BUILD_TIME)\"
src/main.o src/nm_image_index.o: FORCE

src/nm_l10n.o: $(L10N_CATALOGS)
src/nm_ampr_updater.o: src/nm_ampr_ca.inc
src/nm_shellcore_offsets.o: src/nm_shellcore_offsets.inc

.PHONY: FORCE
FORCE:

src/%.o: src/%.c $(HEADERS)
	$(CC) $(CFLAGS) -c -o $@ $<

src/%.o: src/%.S
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f nexusmount.elf nexusmountplus.elf usb-info.elf api-test.elf kill.elf src/*.o $(KERNEL_SYS_STUB_SO) $(ASSET_SRCS) $(PS4PKG_PAGE_HDR) $(PS4PKG_PDB_HDR)
