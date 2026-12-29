#include "hid_descriptor.h"

#include <string.h>

// Item prefixes with the size bits masked off.
#define ITEM_INPUT 0x80
#define ITEM_COLLECTION 0xa0
#define ITEM_END_COLLECTION 0xc0
#define ITEM_USAGE_PAGE 0x04
#define ITEM_LOGICAL_MIN 0x14
#define ITEM_LOGICAL_MAX 0x24
#define ITEM_REPORT_SIZE 0x74
#define ITEM_REPORT_ID 0x84
#define ITEM_REPORT_COUNT 0x94
#define ITEM_PUSH 0xa4
#define ITEM_POP 0xb4
#define ITEM_USAGE 0x08
#define ITEM_USAGE_MIN 0x18
#define ITEM_USAGE_MAX 0x28
#define ITEM_TYPE_MASK 0x0c
#define ITEM_TYPE_MAIN 0x00
#define ITEM_LONG 0xfe

#define INPUT_CONSTANT 0x01
#define INPUT_VARIABLE 0x02
#define INPUT_RELATIVE 0x04
#define COLLECTION_APPLICATION 1

#define MAX_USAGES 16
#define MAX_REPORT_IDS 16
#define MAX_PUSH_DEPTH 4
#define MAX_FIELD_SIZE 16
#define MAX_REPORT_BITS (1024 * 8)

typedef struct {
    uint16_t usage_page;
    uint32_t report_size;
    uint32_t report_count;
    uint8_t report_id;
    int32_t logical_min;
    int32_t logical_max;
    uint32_t logical_max_unsigned;
} globals_t;

typedef struct {
    globals_t globals;
    globals_t stack[MAX_PUSH_DEPTH];
    uint8_t stack_depth;

    uint32_t usages[MAX_USAGES];
    uint8_t usage_count;
    uint32_t usage_min;
    uint32_t usage_max;
    bool have_range;

    uint8_t depth;
    uint32_t application;

    // Reports with different IDs may be described in any order.
    struct {
        uint8_t id;
        uint32_t bits;
    } reports[MAX_REPORT_IDS];
    uint8_t report_count;

    hid_input_handler_t handler;
    void *context;
} parser_t;

static uint32_t full_usage(const parser_t *parser, uint32_t value, uint8_t size) {
    // A four-byte usage carries its own page.
    return size == 4 ? value : (uint32_t)parser->globals.usage_page << 16 | value;
}

// The usage of one field of an input item, or 0. A list's last usage covers
// any fields left over.
static uint32_t field_usage(const parser_t *parser, uint32_t index) {
    if (parser->have_range) {
        uint32_t span = parser->usage_max - parser->usage_min;
        return parser->usage_min + (index < span ? index : span);
    }
    if (parser->usage_count == 0) {
        return 0;
    }
    uint32_t last = parser->usage_count - 1u;
    return parser->usages[index < last ? index : last];
}

static bool add_input(parser_t *parser, uint32_t flags) {
    const globals_t *globals = &parser->globals;
    uint8_t slot = 0;
    while (slot < parser->report_count && parser->reports[slot].id != globals->report_id) {
        slot++;
    }
    if (slot == parser->report_count) {
        if (slot == MAX_REPORT_IDS) {
            return false;
        }
        parser->reports[slot].id = globals->report_id;
        parser->reports[slot].bits = globals->report_id != 0 ? 8 : 0;
        parser->report_count++;
    }

    uint32_t start = parser->reports[slot].bits;
    // Checked separately first so the product can't overflow.
    if (globals->report_size > MAX_REPORT_BITS || globals->report_count > MAX_REPORT_BITS
        || globals->report_size * globals->report_count > MAX_REPORT_BITS - start) {
        return false;
    }
    parser->reports[slot].bits = start + globals->report_size * globals->report_count;

    if ((flags & INPUT_VARIABLE) && !(flags & INPUT_CONSTANT)
        && globals->report_size >= 1 && globals->report_size <= MAX_FIELD_SIZE) {
        hid_input_t input = {
            .application = parser->application,
            .report_id = globals->report_id,
            .position.size = (uint8_t)globals->report_size,
            .relative = (flags & INPUT_RELATIVE) != 0,
            .logical_min = globals->logical_min,
            .logical_max = globals->logical_max,
        };
        // Some devices give a maximum such as 255 in one byte, where it means -1.
        if (globals->logical_min >= 0 && globals->logical_max < 0
            && globals->logical_max_unsigned <= INT32_MAX) {
            input.logical_max = (int32_t)globals->logical_max_unsigned;
        }
        for (uint32_t i = 0; i < globals->report_count; i++) {
            input.usage = field_usage(parser, i);
            input.position.bit = (uint16_t)(start + i * globals->report_size);
            parser->handler(parser->context, &input);
        }
    }
    return true;
}

static bool main_item(parser_t *parser, uint8_t item, uint32_t value) {
    if (item == ITEM_INPUT) {
        return add_input(parser, value);
    }
    if (item == ITEM_COLLECTION) {
        if (parser->depth == 0) {
            parser->application = value == COLLECTION_APPLICATION ? field_usage(parser, 0) : 0;
        }
        return ++parser->depth != 0;
    }
    if (item == ITEM_END_COLLECTION) {
        if (parser->depth == 0) {
            return false;
        }
        if (--parser->depth == 0) {
            parser->application = 0;
        }
    }
    return true;
}

static int32_t sign_extend(uint32_t value, uint8_t size) {
    if (size == 1) {
        return (int8_t)value;
    }
    return size == 2 ? (int16_t)value : (int32_t)value;
}

static bool other_item(parser_t *parser, uint8_t item, uint32_t value, uint8_t size) {
    globals_t *globals = &parser->globals;
    switch (item) {
        case ITEM_USAGE_PAGE:
            globals->usage_page = (uint16_t)value;
            return true;
        case ITEM_LOGICAL_MIN:
            globals->logical_min = sign_extend(value, size);
            return true;
        case ITEM_LOGICAL_MAX:
            globals->logical_max = sign_extend(value, size);
            globals->logical_max_unsigned = value;
            return true;
        case ITEM_REPORT_SIZE:
            globals->report_size = value;
            return true;
        case ITEM_REPORT_COUNT:
            globals->report_count = value;
            return true;
        case ITEM_REPORT_ID:
            globals->report_id = (uint8_t)value;
            return value != 0 && value <= UINT8_MAX;
        case ITEM_PUSH:
            if (parser->stack_depth == MAX_PUSH_DEPTH) {
                return false;
            }
            parser->stack[parser->stack_depth++] = *globals;
            return true;
        case ITEM_POP:
            if (parser->stack_depth == 0) {
                return false;
            }
            *globals = parser->stack[--parser->stack_depth];
            return true;
        case ITEM_USAGE:
            if (parser->usage_count < MAX_USAGES) {
                parser->usages[parser->usage_count++] = full_usage(parser, value, size);
            }
            return true;
        case ITEM_USAGE_MIN:
            parser->usage_min = full_usage(parser, value, size);
            return true;
        case ITEM_USAGE_MAX:
            parser->usage_max = full_usage(parser, value, size);
            parser->have_range = parser->usage_max >= parser->usage_min;
            return true;
        default:
            return true;
    }
}

bool hid_descriptor_walk(const uint8_t *desc, uint16_t len, hid_input_handler_t handler,
                         void *context) {
    parser_t parser;
    memset(&parser, 0, sizeof(parser));
    parser.handler = handler;
    parser.context = context;

    uint32_t i = 0;
    while (i < len) {
        uint8_t prefix = desc[i++];
        if (prefix == ITEM_LONG) {
            if (len - i < 2) {
                return false;
            }
            i += 2u + desc[i]; // no long items are defined
            continue;
        }
        uint8_t size = (prefix & 3) == 3 ? 4 : prefix & 3;
        if (len - i < size) {
            return false;
        }
        uint32_t value = 0;
        for (uint8_t byte = 0; byte < size; byte++) {
            value |= (uint32_t)desc[i++] << (8 * byte);
        }

        uint8_t item = prefix & 0xfc;
        if ((item & ITEM_TYPE_MASK) == ITEM_TYPE_MAIN) {
            if (!main_item(&parser, item, value)) {
                return false;
            }
            // Usages apply only up to the next main item.
            parser.usage_count = 0;
            parser.have_range = false;
        } else if (!other_item(&parser, item, value, size)) {
            return false;
        }
    }

    return true;
}

bool hid_field_fits(hid_field_t field, uint16_t len) {
    return (uint32_t)field.bit + field.size <= (uint32_t)len * 8;
}

uint32_t hid_field_unsigned(const uint8_t *report, hid_field_t field) {
    uint32_t value = 0;
    for (uint8_t i = 0; i < field.size; i++) {
        uint32_t bit = field.bit + i;
        value |= (uint32_t)(report[bit / 8] >> (bit % 8) & 1) << i;
    }
    return value;
}

int32_t hid_field_signed(const uint8_t *report, hid_field_t field) {
    if (field.size == 0) {
        return 0;
    }
    int32_t value = (int32_t)hid_field_unsigned(report, field);
    int32_t sign = (int32_t)1 << (field.size - 1);
    return (value ^ sign) - sign;
}
