// Two flash sectors take turns, so losing power during a save costs at most the
// new settings, never the old ones.
#include "device_config.h"

#include <stdio.h>
#include <string.h>

#include "hardware/flash.h"
#include "pico/flash.h"
#include "pico/stdlib.h"

#include "console_output.h"
#include "usb_host.h"

#define SLOT_COUNT 2
#define SLOT_OFFSET(slot) (PICO_FLASH_SIZE_BYTES - (SLOT_COUNT - (slot)) * FLASH_SECTOR_SIZE)
// Only used to wait for the other core, which PICO_FLASH_ASSUME_CORE1_SAFE skips.
#define FLASH_TIMEOUT_MS 100

_Static_assert(SETTINGS_RECORD_SIZE <= FLASH_PAGE_SIZE, "record must fit one page");

typedef struct {
    uint32_t offset;
    uint8_t page[FLASH_PAGE_SIZE];
} flash_write_t;

static input_mouse_t *shared_mouse;
static critical_section_t *shared_lock;
static settings_t current;
static uint32_t current_sequence;
static uint8_t next_slot;

static const uint8_t *slot_data(uint8_t slot) {
    return (const uint8_t *)(XIP_BASE + SLOT_OFFSET(slot));
}

static void apply(void) {
    critical_section_enter_blocking(shared_lock);
    shared_mouse->config = current.mouse;
    critical_section_exit(shared_lock);
    console_output_set_mouse_options(current.apply_sensitivity_curve,
                                     current.restore_unread_motion);
    usb_host_configure(current.output, current.pad_output, &current.pad_map);
}

void device_config_init(input_mouse_t *mouse, critical_section_t *lock, const settings_t *defaults) {
    shared_mouse = mouse;
    shared_lock = lock;
    current = *defaults;

    bool found = false;
    for (uint8_t slot = 0; slot < SLOT_COUNT; slot++) {
        settings_t stored = *defaults;
        uint32_t sequence;
        if (!settings_decode(slot_data(slot), &stored, &sequence)) {
            continue;
        }
        // Signed difference, so the comparison survives wraparound.
        if (!found || (int32_t)(sequence - current_sequence) > 0) {
            found = true;
            current = stored;
            current_sequence = sequence;
            next_slot = (uint8_t)((slot + 1) % SLOT_COUNT);
        }
    }
    printf("settings: %s\n", found ? "loaded" : "using defaults");
    apply();
}

const settings_t *device_config_current(void) {
    return &current;
}

// Called with interrupts off.
static void write_slot(void *param) {
    const flash_write_t *write = param;
    flash_range_erase(write->offset, FLASH_SECTOR_SIZE);
    flash_range_program(write->offset, write->page, FLASH_PAGE_SIZE);
}

bool device_config_update(const settings_t *settings) {
    static flash_write_t write;
    uint32_t sequence = current_sequence + 1;

    write.offset = SLOT_OFFSET(next_slot);
    memset(write.page, 0xff, sizeof(write.page));
    settings_encode(settings, sequence, write.page);

    int result = flash_safe_execute(write_slot, &write, FLASH_TIMEOUT_MS);
    if (result != PICO_OK
        || memcmp(slot_data(next_slot), write.page, sizeof(write.page)) != 0) {
        printf("settings: save failed (%d)\n", result);
        return false;
    }

    current = *settings;
    current_sequence = sequence;
    next_slot = (uint8_t)((next_slot + 1) % SLOT_COUNT);
    apply();
    printf("settings: saved\n");
    return true;
}
