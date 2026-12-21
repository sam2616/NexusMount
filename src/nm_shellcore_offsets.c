#include "sm_shellcore_offsets.h"

#include <string.h>

#include <stddef.h>

int sceKernelIsGenuineCEX(void);
int sceKernelIsGenuineDevKit(void);
int sceKernelIsGenuineTestKit(void);

static const sm_shellcore_firmware_offsets_t g_shellcore_offsets[] = {
#include "nm_shellcore_offsets.inc"
};

sm_shellcore_kit_t sm_shellcore_detect_kit(void) {
  int retail = sceKernelIsGenuineCEX();
  int devkit = sceKernelIsGenuineDevKit();
  int testkit = sceKernelIsGenuineTestKit();

  if (retail == 1 && devkit == 0 && testkit == 0)
    return SM_SHELLCORE_KIT_RETAIL;
  if (retail == 0 && devkit == 1 && testkit == 0)
    return SM_SHELLCORE_KIT_DEVKIT;
  if (retail == 0 && devkit == 0 && testkit == 1)
    return SM_SHELLCORE_KIT_TESTKIT;
  return SM_SHELLCORE_KIT_UNKNOWN;
}

const char *sm_shellcore_kit_name(sm_shellcore_kit_t kit) {
  switch (kit) {
  case SM_SHELLCORE_KIT_RETAIL:
    return "Retail";
  case SM_SHELLCORE_KIT_DEVKIT:
    return "DevKit";
  case SM_SHELLCORE_KIT_TESTKIT:
    return "TestKit";
  default:
    return "unknown";
  }
}

const sm_shellcore_firmware_offsets_t *
sm_shellcore_offsets_for_firmware(uint32_t raw_firmware, sm_shellcore_kit_t kit) {
  uint16_t firmware = (uint16_t)((raw_firmware >> 16) & 0xffffu);
  for (size_t i = 0;
       i < sizeof(g_shellcore_offsets) / sizeof(g_shellcore_offsets[0]); ++i) {
    if (g_shellcore_offsets[i].firmware == firmware &&
        g_shellcore_offsets[i].kit == kit)
      return &g_shellcore_offsets[i];
  }
  return NULL;
}

/* A profile is confirmed by the call that NexusMount hooks in
 * sceApplicationSpawn2: at the profile's call site there must be a relative call
 * to the profile's known original target (untouched ShellCore) or into the
 * profile's own bridge cave (already hooked by NexusMount). Untouched
 * ShellCore must also start the launch function like a function. */
static bool profile_matches(const sm_shellcore_firmware_offsets_t *profile,
                            uintptr_t image_base, sm_shellcore_read_fn read,
                            void *context) {
  static const uint8_t prologue[] = {0x55, 0x48, 0x89, 0xe5};
  const sm_shellcore_target_offset_t *call_site =
      &profile->targets[SM_SHELLCORE_TARGET_SANDBOX_READY];
  const sm_shellcore_target_offset_t *launch =
      &profile->targets[SM_SHELLCORE_TARGET_LAUNCH_APP];
  uint8_t call[5];
  if (call_site->patch_size != sizeof(call) ||
      call_site->offset > UINTPTR_MAX - image_base - sizeof(call) ||
      profile->sandbox_call_target_offset > UINTPTR_MAX - image_base ||
      profile->bridge_cave_offset > UINTPTR_MAX - image_base)
    return false;
  uintptr_t call_address = image_base + call_site->offset;
  if (!read(context, call_address, call, sizeof(call)) || call[0] != 0xe8)
    return false;
  int32_t rel;
  memcpy(&rel, call + 1, sizeof(rel));
  uintptr_t destination = (uintptr_t)((intptr_t)call_address +
                                      (intptr_t)sizeof(call) + (intptr_t)rel);
  uintptr_t original = image_base + profile->sandbox_call_target_offset;
  uintptr_t cave = image_base + profile->bridge_cave_offset;
  if (destination >= cave && destination - cave < profile->bridge_cave_size)
    return true;
  if (destination != original)
    return false;
  uint8_t head[sizeof(prologue)];
  return launch->offset <= UINTPTR_MAX - image_base &&
         read(context, image_base + launch->offset, head, sizeof(head)) &&
         memcmp(head, prologue, sizeof(prologue)) == 0;
}

const sm_shellcore_firmware_offsets_t *
sm_shellcore_offsets_match(uint32_t raw_firmware, uintptr_t image_base,
                           const sm_shellcore_firmware_offsets_t *preferred,
                           sm_shellcore_read_fn read, void *context) {
  if (!read)
    return NULL;
  if (preferred && profile_matches(preferred, image_base, read, context))
    return preferred;
  uint16_t firmware = (uint16_t)((raw_firmware >> 16) & 0xffffu);
  const sm_shellcore_firmware_offsets_t *found = NULL;
  for (size_t i = 0; i < sm_shellcore_offsets_count(); ++i) {
    const sm_shellcore_firmware_offsets_t *profile = &g_shellcore_offsets[i];
    if (profile == preferred || profile->firmware != firmware)
      continue;
    if (!profile_matches(profile, image_base, read, context))
      continue;
    if (found)
      return NULL; // two profiles fit: do not guess
    found = profile;
  }
  return found;
}

size_t sm_shellcore_offsets_count(void) {
  return sizeof(g_shellcore_offsets) / sizeof(g_shellcore_offsets[0]);
}

const sm_shellcore_firmware_offsets_t *sm_shellcore_offsets_at(size_t index) {
  return index < sm_shellcore_offsets_count() ? &g_shellcore_offsets[index]
                                              : NULL;
}

const char *sm_shellcore_target_name(sm_shellcore_target_t target) {
  switch (target) {
  case SM_SHELLCORE_TARGET_LAUNCH_APP:
    return "launchApp";
  case SM_SHELLCORE_TARGET_SANDBOX_READY:
    return "sceApplicationSpawn2 call";
  case SM_SHELLCORE_TARGET_INSTALL_TITLE_DIR:
    return "AppInstallTitleDirMain";
  case SM_SHELLCORE_TARGET_INSTALL_ALL:
    return "AppInstallAll";
  default:
    return "unknown";
  }
}
