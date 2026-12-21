#ifndef SM_SHELLCORE_OFFSETS_H
#define SM_SHELLCORE_OFFSETS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
  // The existing generated profiles are Retail and omit the kit field.
  SM_SHELLCORE_KIT_RETAIL = 0,
  SM_SHELLCORE_KIT_DEVKIT,
  SM_SHELLCORE_KIT_TESTKIT,
  SM_SHELLCORE_KIT_UNKNOWN
} sm_shellcore_kit_t;

typedef enum {
  SM_SHELLCORE_TARGET_LAUNCH_APP = 0,
  SM_SHELLCORE_TARGET_SANDBOX_READY,
  SM_SHELLCORE_TARGET_INSTALL_TITLE_DIR,
  SM_SHELLCORE_TARGET_INSTALL_ALL,
  SM_SHELLCORE_TARGET_COUNT
} sm_shellcore_target_t;

typedef struct {
  uintptr_t offset;
  uint8_t patch_size;
} sm_shellcore_target_offset_t;

typedef struct {
  uint16_t firmware;
  sm_shellcore_kit_t kit;
  const char *name;
  uintptr_t bridge_cave_offset;
  size_t bridge_cave_size;
  uintptr_t sandbox_call_target_offset;
  sm_shellcore_target_offset_t targets[SM_SHELLCORE_TARGET_COUNT];
} sm_shellcore_firmware_offsets_t;

// Read callback used to look at the running ShellCore (read-only).
typedef bool (*sm_shellcore_read_fn)(void *context, uintptr_t address,
                                     void *buffer, size_t size);

// The kit flags of the kernel can be wrong (a retail console with debug or
// "testkit" patches reports TestKit), and the profile picked from them then
// points into the wrong code. Look at ShellCore itself: return the profile of
// this firmware whose hook sites match what is mapped at image_base, preferring
// `preferred`. Returns NULL when no profile can be confirmed (keep `preferred`).
const sm_shellcore_firmware_offsets_t *
sm_shellcore_offsets_match(uint32_t raw_firmware, uintptr_t image_base,
                           const sm_shellcore_firmware_offsets_t *preferred,
                           sm_shellcore_read_fn read, void *context);

// Every profile in the table, for read-only diagnostics.
size_t sm_shellcore_offsets_count(void);
const sm_shellcore_firmware_offsets_t *sm_shellcore_offsets_at(size_t index);

sm_shellcore_kit_t sm_shellcore_detect_kit(void);
const char *sm_shellcore_kit_name(sm_shellcore_kit_t kit);
const sm_shellcore_firmware_offsets_t *
sm_shellcore_offsets_for_firmware(uint32_t raw_firmware, sm_shellcore_kit_t kit);
const char *sm_shellcore_target_name(sm_shellcore_target_t target);

#endif
