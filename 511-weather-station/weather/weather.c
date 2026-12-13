#include "weather/weather.h"

#include "bme280-driver.h"
#include "platform/platform.h"

static platform_bme_bus_t bus = {.address = 0x76};
static bme280_t sensor = {
    .interface = &bus,
    .read = platform_bme_read,
    .log = platform_bme_log,
    .write = platform_bme_write,
    .time_us = platform_time_us,
};
static bool telemetry_needs_init = true;

static weather_sample_t to_weather_sample(const bme280_sample_t *raw)
{
    bool negative = raw->temperature_centi_c < 0;
    uint32_t centi = (uint32_t)raw->temperature_centi_c;
    uint32_t deci = ((negative ? 0u - centi : centi) + 5u) / 10u;

    return (weather_sample_t){
        .temperature_deci_c = negative ? -(int32_t)deci : (int32_t)deci,
        .pressure_mm_hg = (raw->pressure_pa * 1000u + 66661u) / 133322u,
        .humidity_deci_pct = raw->humidity_milli_pct / 100u + (raw->humidity_milli_pct % 100u >= 50u),
    };
}

bool get_weather_sample(weather_sample_t* weather_sample)
{
    bme280_status_t status = BME280_OK;
    if (telemetry_needs_init)
        status = bme280_init(&sensor);

    bme280_sample_t sample;
    if (status == BME280_OK)
        status = bme280_measure(&sensor, &sample);

    telemetry_needs_init = status != BME280_OK;
    if(status != BME280_OK)
        return false;

    *weather_sample = to_weather_sample(&sample);
    return true;
}