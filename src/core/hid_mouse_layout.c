#include "hid_mouse_layout.h"

#include <stddef.h>
#include <string.h>

#define USAGE_MOUSE 0x00010002u
#define USAGE_X 0x00010030u
#define USAGE_Y 0x00010031u
#define USAGE_BUTTON_LEFT 0x00090001u
#define USAGE_BUTTON_RIGHT 0x00090002u

static bool complete(const hid_mouse_layout_t *layout) {
    return layout->left.size != 0 && layout->x.size != 0 && layout->y.size != 0;
}

static void add_field(void *context, const hid_input_t *input) {
    hid_mouse_layout_t *layout = context;
    hid_field_t *field = NULL;
    if (input->application != USAGE_MOUSE) {
        return;
    }
    if (input->usage == USAGE_X && input->relative) {
        field = &layout->x;
    } else if (input->usage == USAGE_Y && input->relative) {
        field = &layout->y;
    } else if (input->usage == USAGE_BUTTON_LEFT) {
        field = &layout->left;
    } else if (input->usage == USAGE_BUTTON_RIGHT) {
        field = &layout->right;
    }
    if (field == NULL) {
        return;
    }

    if (layout->report_id != input->report_id) {
        if (complete(layout)) {
            return; // the first whole mouse wins
        }
        memset(layout, 0, sizeof(*layout));
        layout->report_id = input->report_id;
    }
    if (field->size == 0) {
        *field = input->position;
    }
}

bool hid_mouse_layout_parse(const uint8_t *desc, uint16_t len, hid_mouse_layout_t *out) {
    hid_mouse_layout_t layout;
    memset(&layout, 0, sizeof(layout));
    if (!hid_descriptor_walk(desc, len, add_field, &layout) || !complete(&layout)) {
        return false;
    }
    *out = layout;
    return true;
}

bool hid_mouse_layout_decode(const hid_mouse_layout_t *layout, const uint8_t *report, uint16_t len,
                             hid_mouse_sample_t *out) {
    if (len == 0 || (layout->report_id != 0 && report[0] != layout->report_id)
        || !hid_field_fits(layout->left, len) || !hid_field_fits(layout->right, len)
        || !hid_field_fits(layout->x, len) || !hid_field_fits(layout->y, len)) {
        return false;
    }
    out->left = hid_field_unsigned(report, layout->left) != 0;
    out->right = hid_field_unsigned(report, layout->right) != 0;
    out->dx = hid_field_signed(report, layout->x);
    out->dy = hid_field_signed(report, layout->y);
    return true;
}
