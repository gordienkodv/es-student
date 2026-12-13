#pragma once

#include <stdint.h>
#include <stdbool.h>

typedef struct
{
    int32_t temperature_deci_c;
    uint32_t pressure_mm_hg;
    uint32_t humidity_deci_pct;
} weather_sample_t;

bool get_weather_sample(weather_sample_t* weather_sample);
