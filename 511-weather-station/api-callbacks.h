#pragma once

#include <stdbool.h>
#include "ui/ui.h"

bool api_init(void *context);
void logic_handle(ui_t *ui);
