/* Exercise the production privilege boundary, including post-syscall failures. */
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#include "sm_shellcore_offsets.h"

#define SCE_AUTHID_DEBUGGER UINT64_C(0x4800000000010003)
#define ORIGINAL_AUTHID UINT64_C(0x4800000000000006)
static uint64_t authid;
static uint8_t caps[16];
static unsigned auth_writes, cap_writes, calls, logs;
static bool fail_setup, fail_restore, fail_call;
static int retail, devkit, testkit;

int sceKernelIsGenuineCEX(void) { return retail; }
int sceKernelIsGenuineDevKit(void) { return devkit; }
int sceKernelIsGenuineTestKit(void) { return testkit; }

static void test_kit_profiles(void) {
  const uint32_t firmware = 0x13600001u;
  assert(sm_shellcore_detect_kit() == SM_SHELLCORE_KIT_UNKNOWN);
  retail = 1;
  assert(sm_shellcore_detect_kit() == SM_SHELLCORE_KIT_RETAIL);
  const sm_shellcore_firmware_offsets_t *profile =
      sm_shellcore_offsets_for_firmware(firmware, sm_shellcore_detect_kit());
  assert(profile && profile->firmware == 0x1360u);
  assert(profile->kit == SM_SHELLCORE_KIT_RETAIL);
  assert(!sm_shellcore_offsets_for_firmware(0, sm_shellcore_detect_kit()));

  devkit = 1;
  assert(sm_shellcore_detect_kit() == SM_SHELLCORE_KIT_UNKNOWN);
  retail = 0;
  assert(sm_shellcore_detect_kit() == SM_SHELLCORE_KIT_DEVKIT);
  profile = sm_shellcore_offsets_for_firmware(firmware, sm_shellcore_detect_kit());
  assert(profile && profile->kit == SM_SHELLCORE_KIT_DEVKIT);
  assert(profile->targets[SM_SHELLCORE_TARGET_LAUNCH_APP].offset == 0x6aa2c0u);

  devkit = 0;
  testkit = 1;
  assert(sm_shellcore_detect_kit() == SM_SHELLCORE_KIT_TESTKIT);
  profile = sm_shellcore_offsets_for_firmware(firmware, sm_shellcore_detect_kit());
  assert(profile && profile->kit == SM_SHELLCORE_KIT_TESTKIT);
  assert(profile->targets[SM_SHELLCORE_TARGET_LAUNCH_APP].offset == 0x6a86f0u);
  profile = sm_shellcore_offsets_for_firmware(0x04000000u,
                                              sm_shellcore_detect_kit());
  assert(profile && profile->kit == SM_SHELLCORE_KIT_TESTKIT);
  assert(profile->targets[SM_SHELLCORE_TARGET_LAUNCH_APP].offset == 0x43b540u);
  profile = sm_shellcore_offsets_for_firmware(0x10000000u,
                                              sm_shellcore_detect_kit());
  assert(profile && profile->kit == SM_SHELLCORE_KIT_TESTKIT);
  assert(profile->targets[SM_SHELLCORE_TARGET_INSTALL_ALL].offset == 0x17f69b0u);
  profile = sm_shellcore_offsets_for_firmware(0x12000000u,
                                              sm_shellcore_detect_kit());
  assert(profile && profile->kit == SM_SHELLCORE_KIT_TESTKIT);
  assert(profile->targets[SM_SHELLCORE_TARGET_LAUNCH_APP].offset == 0x661a50u);

  devkit = -1;
  assert(sm_shellcore_detect_kit() == SM_SHELLCORE_KIT_UNKNOWN);
  assert(!sm_shellcore_offsets_for_firmware(firmware, sm_shellcore_detect_kit()));
}

static uint64_t kernel_get_ucred_authid(pid_t pid) { assert(pid == getpid()); return authid; }
static int kernel_get_ucred_caps(pid_t pid, uint8_t *out) {
  assert(pid == getpid()); memcpy(out, caps, sizeof(caps)); return 0;
}
static int kernel_set_ucred_authid(pid_t pid, uint64_t value) {
  assert(pid == getpid()); auth_writes++;
  errno = EIO; // restoration must not overwrite a ptrace failure's errno
  if ((fail_setup && value == SCE_AUTHID_DEBUGGER) ||
      (fail_restore && value == ORIGINAL_AUTHID)) return -1;
  authid = value; return 0;
}
static int kernel_set_ucred_caps(pid_t pid, const uint8_t *value) {
  assert(pid == getpid()); cap_writes++;
  memcpy(caps, value, sizeof(caps)); errno = EIO; return 0;
}
static int ptrace(int request, pid_t pid, caddr_t address, int data) {
  assert(request == 123 && pid == 456 && address == NULL && data == 0);
  assert(authid == SCE_AUTHID_DEBUGGER);
  for (size_t i = 0; i < sizeof(caps); ++i) assert(caps[i] == 255);
  calls++;
  if (fail_call) { errno = EBUSY; return -1; }
  return 0;
}
static void log_debug(const char *format, ...) { assert(format); logs++; }
#include "remote_ptrace.inc"

static void reset(void) {
  authid = ORIGINAL_AUTHID;
  memset(caps, 255, sizeof(caps));
  auth_writes = cap_writes = calls = logs = 0;
  fail_setup = fail_restore = fail_call = false;
}
/* A retail console with debug/testkit patches reports TestKit: the profile must be
 * confirmed against the code mapped in ShellCore, never taken from the flags alone. */
#define FAKE_IMAGE_SIZE 0x1900000u
static uint8_t fake_image[FAKE_IMAGE_SIZE];
typedef struct {
  uintptr_t base;
  bool fail;
} fake_shellcore_t;

static bool fake_read(void *context, uintptr_t address, void *buffer, size_t size) {
  const fake_shellcore_t *f = context;
  if (f->fail || address < f->base || address - f->base > FAKE_IMAGE_SIZE - size)
    return false;
  memcpy(buffer, fake_image + (address - f->base), size);
  return true;
}

static void plant_profile(uintptr_t base, const sm_shellcore_firmware_offsets_t *p,
                          bool hooked) {
  static const uint8_t prologue[] = {0x55, 0x48, 0x89, 0xe5};
  const size_t launch = p->targets[SM_SHELLCORE_TARGET_LAUNCH_APP].offset;
  const size_t site = p->targets[SM_SHELLCORE_TARGET_SANDBOX_READY].offset;
  memcpy(fake_image + launch, prologue, sizeof(prologue));
  uintptr_t destination =
      base + (hooked ? p->bridge_cave_offset + 0x40u : p->sandbox_call_target_offset);
  int32_t rel = (int32_t)(destination - (base + site + 5u));
  fake_image[site] = 0xe8;
  memcpy(fake_image + site + 1, &rel, sizeof(rel));
}

static void test_profile_confirmation(void) {
  const uint32_t firmware = 0x10000000u;
  const uintptr_t base = 0x38158000u;
  fake_shellcore_t fake = {.base = base};
  const sm_shellcore_firmware_offsets_t *retail_profile =
      sm_shellcore_offsets_for_firmware(firmware, SM_SHELLCORE_KIT_RETAIL);
  const sm_shellcore_firmware_offsets_t *testkit_profile =
      sm_shellcore_offsets_for_firmware(firmware, SM_SHELLCORE_KIT_TESTKIT);
  assert(retail_profile && testkit_profile && retail_profile != testkit_profile);

  // Retail ShellCore, kernel says TestKit: the retail profile is chosen.
  memset(fake_image, 0, sizeof(fake_image));
  plant_profile(base, retail_profile, false);
  assert(sm_shellcore_offsets_match(firmware, base, testkit_profile, fake_read,
                                    &fake) == retail_profile);
  assert(sm_shellcore_offsets_match(firmware, base, retail_profile, fake_read,
                                    &fake) == retail_profile);

  // Our own bridge already installed under the retail profile is recognised too.
  memset(fake_image, 0, sizeof(fake_image));
  plant_profile(base, retail_profile, true);
  assert(sm_shellcore_offsets_match(firmware, base, testkit_profile, fake_read,
                                    &fake) == retail_profile);

  // A real TestKit ShellCore keeps the TestKit profile whichever way it is asked.
  memset(fake_image, 0, sizeof(fake_image));
  plant_profile(base, testkit_profile, false);
  assert(sm_shellcore_offsets_match(firmware, base, testkit_profile, fake_read,
                                    &fake) == testkit_profile);
  assert(sm_shellcore_offsets_match(firmware, base, retail_profile, fake_read,
                                    &fake) == testkit_profile);

  // Nothing recognisable, a broken launch prologue, a call to somewhere else or
  // unreadable memory: no profile is confirmed.
  memset(fake_image, 0, sizeof(fake_image));
  assert(!sm_shellcore_offsets_match(firmware, base, testkit_profile, fake_read, &fake));
  plant_profile(base, retail_profile, false);
  fake_image[retail_profile->targets[SM_SHELLCORE_TARGET_LAUNCH_APP].offset] = 0x89;
  assert(!sm_shellcore_offsets_match(firmware, base, testkit_profile, fake_read, &fake));
  plant_profile(base, retail_profile, false);
  fake_image[retail_profile->targets[SM_SHELLCORE_TARGET_SANDBOX_READY].offset + 1] ^= 0x10;
  assert(!sm_shellcore_offsets_match(firmware, base, testkit_profile, fake_read, &fake));
  plant_profile(base, retail_profile, false);
  fake.fail = true;
  assert(!sm_shellcore_offsets_match(firmware, base, testkit_profile, fake_read, &fake));
  fake.fail = false;
  assert(!sm_shellcore_offsets_match(firmware, base, testkit_profile, NULL, &fake));
  assert(!sm_shellcore_offsets_match(0, base, NULL, fake_read, &fake));
}

int main(void) {
  test_kit_profiles();
  test_profile_confirmation();
  reset();
  assert(privileged_ptrace(123, 456, NULL, 0) == 0);
  assert(authid == ORIGINAL_AUTHID && auth_writes == 2 && !cap_writes && calls == 1);
  reset();
  authid = SCE_AUTHID_DEBUGGER;
  assert(privileged_ptrace(123, 456, NULL, 0) == 0);
  assert(!auth_writes && !cap_writes && calls == 1);
  reset();
  memset(caps, 0, sizeof(caps));
  assert(privileged_ptrace(123, 456, NULL, 0) == 0);
  assert(cap_writes == 2 && auth_writes == 2 && calls == 1);
  for (size_t i = 0; i < sizeof(caps); ++i) assert(caps[i] == 0);
  reset();
  fail_setup = true;
  assert(privileged_ptrace(123, 456, NULL, 0) == -1 && !calls);
  assert(authid == ORIGINAL_AUTHID && !cap_writes);
  reset();
  fail_restore = true;
  assert(privileged_ptrace(123, 456, NULL, 0) == 0);
  assert(calls == 1 && logs == 1); // successful ptrace must remain successful
  reset();
  fail_call = true;
  assert(privileged_ptrace(123, 456, NULL, 0) == -1 && errno == EBUSY);
  assert(authid == ORIGINAL_AUTHID && calls == 1 && !logs);
  puts("ShellCore ptrace: actual operation result, errno, restoration failures and skipped redundant credential writes passed");
  return 0;
}
