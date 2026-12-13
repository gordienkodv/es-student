#include "api/api-commands.h"
#include "api-callbacks.h"
#include "api-parser/api-parser.h"
#include "weather/weather.h"
#include "clock/clock.h"
#include "middleware/middleware.h"
#include "platform/platform.h"
#include <stdio.h>
#include <inttypes.h>

static const ili9341_driver_t *ili9341 = NULL;
static const display_mif_t *display = NULL;

bool api_init(void *context)
{
    if (context == NULL)
    {
        return false;
    }

    const middleware_t *middleware = context;
    ili9341 = &middleware->ili9341;

    if (!ili9341_bus_test(ili9341))
    {
        return false;
    }

    display = &middleware->display;

    return true;
}

static void version_command(const command_t *command)
{
    if (command->argc != 0)
    {
        puts("ERR_ARGS");
        return;
    }

    puts("OK 511-weather-station");
}

static void measure_command(const command_t *command)
{
    if (command->argc != 0)
    {
        puts("ERR_ARGS");
        return;
    }

    weather_sample_t weather_sample;
    if(get_weather_sample(&weather_sample))
    {
        int32_t t = weather_sample.temperature_deci_c;
        uint32_t magnitude = (uint32_t)(t < 0 ? -(int64_t)t : t);
        uint32_t h = weather_sample.humidity_deci_pct;

        printf("OK %s%" PRIu32 ".%01" PRIu32 " C, %" PRIu32
               " mm Hg, %" PRIu32 ".%01" PRIu32 " %%RH\n",
               t < 0 ? "-" : "", magnitude / 10, magnitude % 10,
               weather_sample.pressure_mm_hg, h / 10, h % 10);
    }
    else
        printf("ERR_SENSOR\n");
}

static void time_set_command(const command_t *command)
{
    if (command->argc != 2)
    {
        puts("ERR_ARGS");
        return;
    }

    clock_datetime_t datetime;

    if(!api_parse_datetime(command, &datetime))
    {
        puts("ERR_ARGS");
        return;
    }

    if(!clock_set(&datetime))
    {
        puts("clock_set problem");
        return;
    }

    puts("OK");
}

static uint32_t period_ms = 1000;
static uint64_t next_poll_us = 0;

void logic_handle(ui_t *ui)
{
    uint64_t now = platform_time_us(NULL);
    if (now < next_poll_us)
        return;

    next_poll_us = now + (uint64_t)period_ms * 1000;

    weather_sample_t weather_sample;
    if(get_weather_sample(&weather_sample))
        ui_draw_measurements(ui, &weather_sample);

    clock_datetime_t datetime;
    if(clock_get(&datetime))
    {
        char date[32], time[16];
        clock_format(&datetime, date, sizeof(date), time, sizeof(time));
        ui_draw_clock(ui, date, time);
    }
}

const api_command_t api_commands[] = {
    {"version", "show firmware name", version_command},
    {"measure", "T, P and H", measure_command},
    {"time_set", "set datatime", time_set_command},
};

const uint32_t api_command_count = sizeof api_commands / sizeof api_commands[0];
