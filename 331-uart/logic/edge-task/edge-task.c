#include "edge-task/edge-task.h"

#include "systime/systime.h"

#define EMPTY_V 0.05f
#define RISE_V 2.0f
#define FULL_V 3.2f
#define FALL_V 1.3f
#define TIMEOUT_US 2000000

typedef enum {
    EDGE_STATE_IDLE,
    EDGE_STATE_DISCHARGE,
    EDGE_STATE_RISE,
    EDGE_STATE_CHARGE,
    EDGE_STATE_FALL,
} edge_state_t;

static edge_state_t edge_state = EDGE_STATE_IDLE;
static platform_line_mode_t line_mode;
static edge_task_callback_t edge_task_callback;
static uint32_t phase_start;
static uint32_t rise_us;

static void enter(edge_state_t next, bool line_high)
{
    platform_line_set(line_mode, line_high);
    phase_start = systime_us();
    edge_state = next;
}

static void finish(bool ok, uint32_t fall_us)
{
    edge_state = EDGE_STATE_IDLE;
    edge_task_callback(line_mode, ok, rise_us, fall_us);
}

bool edge_task_start(platform_line_mode_t mode, edge_task_callback_t on_done)
{
    if (edge_state != EDGE_STATE_IDLE)
        return false;

    line_mode = mode;
    edge_task_callback = on_done;

    platform_line_set(mode, false);
    phase_start = systime_us();
    edge_state = EDGE_STATE_DISCHARGE;
    return true;
}

void edge_task_handle(void)
{
    if (edge_state == EDGE_STATE_IDLE)
        return;

    uint32_t now = systime_us();

    if (now - phase_start > TIMEOUT_US)
    {
        rise_us = 0;
        finish(false, 0);
        return;
    }

    float voltage = platform_voltage_read();

    switch (edge_state)
    {
    case EDGE_STATE_DISCHARGE:
        if (voltage < EMPTY_V)
            enter(EDGE_STATE_RISE, true);
        break;

    case EDGE_STATE_RISE:
        if (voltage > RISE_V)
        {
            rise_us = now - phase_start;
            enter(EDGE_STATE_CHARGE, true);
        }
        break;

    case EDGE_STATE_CHARGE:
        if (voltage > FULL_V)
            enter(EDGE_STATE_FALL, false);
        break;

    case EDGE_STATE_FALL:
        if (voltage < FALL_V)
            finish(true, now - phase_start);
        break;
    
    case(EDGE_STATE_IDLE):
        break;
    }
}
