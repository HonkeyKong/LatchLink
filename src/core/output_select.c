#include "output_select.h"

void output_select_attach(output_select_t *select, input_source_t source) {
    select->attached[source] = true;
    if (!select->attached[select->active]) {
        select->active = source;
    }
}

void output_select_detach(output_select_t *select, input_source_t source) {
    input_source_t other = source == INPUT_SOURCE_PAD ? INPUT_SOURCE_MOUSE : INPUT_SOURCE_PAD;
    select->attached[source] = false;
    if (select->active == source && select->attached[other]) {
        select->active = other;
    }
}

void output_select_press(output_select_t *select, input_source_t source) {
    if (select->attached[source]) {
        select->active = source;
    }
}

output_protocol_t output_select_protocol(const output_select_t *select) {
    return select->output[select->active];
}
