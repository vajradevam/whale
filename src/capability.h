#pragma once

#include <stdbool.h>

int drop_capabilities(int *retain_caps, int cap_count, int *drop_caps, int drop_count);
