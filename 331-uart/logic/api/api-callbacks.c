#include "api-commands.h"

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <errno.h>
#include <string.h>
#include <ctype.h>

#include "device/device.h"
#include "profiling/profiling.h"
#include "stdio-text-protocol/stdio-text-protocol.h"
#include "systime/systime.h"

#include "button-task/button-task.h"
#include "led-task/led-task.h"
#include "pi-task/pi-task.h"
#include "edge-task/edge-task.h"
#include "uart-task/uart-task.h"
#include "block-task/block-task.h"

#include "firmware.h"

#define MAX_ECHO_SYMBOLS 32
#define BLOCK_SIZE 64

#define SCOPE_SAMPLES PLATFORM_BLOCK_MAX
#define SCOPE_BAUD_MIN 9600
#define SCOPE_TEXT_MAX 4

static device_info_t device_info;
static profiling_result_t profiling_result[TIMERS_NUMBER];

static void cmd_info(const command_t *command);
static void cmd_uptime(const command_t *command);
static void cmd_profiling(const command_t *command);
static void cmd_profiling_reset(const command_t *command);
static void cmd_led_enable(const command_t *command);
static void cmd_led_disable(const command_t *command);
static void cmd_led_blink(const command_t *command);
static void cmd_led_period(const command_t *command);
static void cmd_button(const command_t *command);
static void cmd_pi_start(const command_t *command);
static void cmd_pi(const command_t *command);
static void cmd_edge(const command_t *command);
static void cmd_loop(const command_t *command);
static void cmd_echo(const command_t *command);
static void cmd_link(const command_t *command);
static void cmd_baud_shift(const command_t *command);
static void cmd_text(const command_t *command);
static void cmd_parity(const command_t *command);
static void cmd_block(const command_t *command);
static void cmd_scope(const command_t *command);

const api_command_t commands[] = {
    { "info", "device passport", cmd_info },
    { "uptime", "time since reset", cmd_uptime },
    { "profiling", "get profiling info", cmd_profiling },
    { "profiling_reset", "reset profiling info", cmd_profiling_reset },
    { "led_enable", "enable led", cmd_led_enable},
    { "led_disable", "disable led", cmd_led_disable},
    { "led_blink", "blink led", cmd_led_blink},
    { "led_period", "set led blink period", cmd_led_period},
    { "button", "button state", cmd_button},
    { "pi_start", "start pi calculation", cmd_pi_start},
    { "pi", "get pi value", cmd_pi},
    { "edge", "rise and fall of the RC line: edge pp|od", cmd_edge },
    { "loop", "UART0 loopback: loop internal|pins", cmd_loop },
    { "echo", "text through UART0 and back: echo <text>", cmd_echo },
    { "link", "text from UART0 to UART1 and back: link <text>", cmd_link },
    { "baud_shift", "shift UART1 baud rate: baud_shift <percent>", cmd_baud_shift },
    { "text", "32 characters from UART1 to UART0", cmd_text },
    { "parity", "parity of UART0 and UART1: parity <rx> <tx>", cmd_parity },
    { "block", "64 bytes from UART1 to UART0: block irq|poll", cmd_block },
    { "scope", "UART0 line on ADC: scope <baud> <text>", cmd_scope },
};

const uint32_t command_count = sizeof(commands) / sizeof(commands[0]);

static bool parse_u32(const char *text, uint32_t *value)
{
    if (!isdigit((unsigned char)text[0]))
        return false;

    char *end;
    errno = 0;
    unsigned long number = strtoul(text, &end, 10);

    if (*end != '\0' || errno == ERANGE || number > UINT32_MAX)
        return false;

    *value = (uint32_t)number;
    return true;
}

static void cmd_info(const command_t *command)
{
    device_get_info(&device_info);
    printf("name: %s\n", FIRMWARE_NAME);
    printf("version: %s\n", FIRMWARE_VERSION);
    printf("project: %s\n", FIRMWARE_PROJECT);
    printf("repo: %s\n", FIRMWARE_REPO);
    printf("board: %s\n", device_info.board);
    printf("serial: %s\n", device_info.serial);
    printf("chip: manufacturer 0x%03x, part 0x%04x, revision %u\n", (unsigned)device_info.chip_manufacturer, (unsigned)device_info.chip_part, (unsigned)device_info.chip_revision);
    printf("pico-sdk: %s\n", device_info.sdk_version);
}

static void cmd_uptime(const command_t *command)
{
    printf("uptime: %llu ms\n", systime_us() / 1000);
}

static const uint32_t CALC_PI_TERMS = 1000000;

static void cmd_pi_start(const command_t *command)
{
    uint32_t value = 0;

    if (command->argc == 0)
    {
        if (!pi_task_start(CALC_PI_TERMS))
            printf("error: pi is busy\n");
        else
            printf("pi: started, %u terms\n", (unsigned)CALC_PI_TERMS);
    }
    else if( !parse_u32(command->argv[0], &value) || (command->argc!=1))
    {
        printf("error: usage pi_start [terms]\n");
    }
    else
    {
        if(value == 0)
            {
                printf("error: terms must be greater than 0\n");
                return;
            }
        if (!pi_task_start(value))
            printf("error: pi is busy\n");
        else
            printf("pi: started, %u terms\n", (unsigned)value);
    }
}

static void cmd_pi(const command_t *command)
{
    pi_answer_t *pi_answer = pi_task_get_result();
    switch(pi_answer->pi_state)
    {
        case PI_NEVER_STARTED:
            printf("pi: not started\n");
            break;
        case PI_RUNNING:
            printf("pi: running\n");
            break;
        case PI_FINISHED:
            printf("pi: %.9f in %u ms\n", pi_answer->pi, (unsigned)(pi_answer->total_us/1000));
            break;
    }
}

static void cmd_profiling(const command_t *command)
{
    if(PROFILING_ENABLED)
        for(int id=0; id<TIMERS_NUMBER; id++)
            if(profiling_get(id, &profiling_result[id]))
                printf("%-10s count %-10u mean %.2f us  max %u us\n", profiling_result[id].name, (unsigned)profiling_result[id].number_starts, profiling_result[id].mean_us, (unsigned)profiling_result[id].max_us);
            else{;}
    else
        printf("profiling is disabled in this build\n");
}

static void cmd_profiling_reset(const command_t *command)
{
    profiling_reset();
    printf("profiling reset\n");
}

static void print_led_state(void);

static void cmd_led_enable(const command_t *command)
{
    led_task_set_state(LED_STATE_ON);
    print_led_state();
}

static void cmd_led_disable(const command_t *command)
{
    led_task_set_state(LED_STATE_OFF);
    print_led_state();
}

static void cmd_led_blink(const command_t *command)
{
    led_task_set_state(LED_STATE_BLINK);
    print_led_state();
}

static void cmd_led_period(const command_t *command)
{
    uint32_t period_ms;

    if (command->argc != 1 || !parse_u32(command->argv[0], &period_ms))
    {
        printf("error: usage led_period <period_ms>\n");
        return;
    }

    if (!led_task_set_period_ms(period_ms))
    {
        printf("error: period_ms must be greater than 0\n");
        return;
    }

    print_led_state();
}

static void print_led_state(void)
{
        switch (led_task_get_state()) {
    case LED_STATE_OFF:
        printf("led: off, period %u ms\n", (unsigned)led_task_get_period_ms());
        break;
    case LED_STATE_ON:
        printf("led: on, period %u ms\n", (unsigned)led_task_get_period_ms());
        break;
    case LED_STATE_BLINK:
        printf("led: blink, period %u ms\n", (unsigned)led_task_get_period_ms());
        break;
    }
}

static void cmd_button(const command_t *command)
{
    if(button_task_is_pressed())
        printf("button: released, presses %u\n", (unsigned)button_task_get_press_count());
    else
        printf("button: pressed, presses %u\n", (unsigned)button_task_get_press_count());
}

static void print_edge(platform_line_mode_t mode, bool ok, uint32_t rise_us, uint32_t fall_us)
{
    char *mode_str = "pp";
    if(mode == PLATFORM_LINE_OPEN_DRAIN)
        mode_str = "od";

    if(ok)
        printf("edge %s: rise %.1f ms, fall %.1f ms\n", mode_str, rise_us/1e3, fall_us/1e3);
    else
        printf("edge %s: timeout\n", mode_str);
}

static void cmd_edge(const command_t *command)
{
    if((command->argc != 1) || ((strcmp(command->argv[0], "pp") != 0 && strcmp(command->argv[0], "od") != 0)))
    {
        printf("error: usage edge pp|od\n");
        return;
    }

    platform_line_mode_t mode = PLATFORM_LINE_PUSH_PULL;

    if(strcmp(command->argv[0], "od") == 0)
        mode = PLATFORM_LINE_OPEN_DRAIN;

    if(!edge_task_start(mode, print_edge))
        printf("error: edge is busy\n");
}

static void print_bytes(const uint8_t *data, size_t size)
{
    char text[UART_TASK_MAX+1];
    size_t i;

    for (i = 0; i < size ; i++)
        text[i] = (isprint(data[i]) != 0) ? (char)data[i] : '.';
    text[i] = '\0';

    printf("%s", text);
}

static void print_errors(uint32_t errors)
{
    char text[32];
    size_t n = 0;

    if (errors == 0)
    {
        printf("err: none");
        return;
    }

    n += snprintf(text + n, sizeof(text) - n, "err:");
    if ((errors & PLATFORM_UART_FE) != 0)
        n += snprintf(text + n, sizeof(text) - n, " FE");
    if ((errors & PLATFORM_UART_PE) != 0)
        n += snprintf(text + n, sizeof(text) - n, " PE");
    if ((errors & PLATFORM_UART_BE) != 0)
        n += snprintf(text + n, sizeof(text) - n, " BE");
    if ((errors & PLATFORM_UART_OE) != 0)
        snprintf(text + n, sizeof(text) - n, " OE");

    printf("%s", text);
}

static void cmd_loop(const command_t *command)
{
    if((command->argc != 1) || ((strcmp(command->argv[0], "internal") != 0 && strcmp(command->argv[0], "pins") != 0)))
    {
        printf("error: usage loop internal|pins\n");
        return;
    }

    if(strcmp(command->argv[0], "internal") == 0)
        platform_uart_loop_set(true);
    else
        platform_uart_loop_set(false);

    printf("loop: %s\n", command->argv[0]);
}

static void print_echo(const uint8_t *data, size_t size, uint32_t errors)
{
    printf("rx: ");
    print_bytes(data, size);
    printf(" ");
    print_errors(errors);
    printf("\n");
}

static void cmd_echo(const command_t *command)
{
    if(command->argc != 1)
    {
        printf("error: usage echo <text>\n");
        return;
    }

    if(strlen(command->argv[0]) > MAX_ECHO_SYMBOLS)
    {
        printf("error: text longer than %u\n", (unsigned)MAX_ECHO_SYMBOLS);
        return;
    }

    if(!uart_task_start(PLATFORM_UART0, PLATFORM_UART0, (const uint8_t *)(command->argv[0]), strlen(command->argv[0]), print_echo))
    {
        printf("error: uart is busy\n");
        return;
    }
}

static const char text_line[] = "0123456789ABCDEFGHIJKLMNOPQRSTUV";
static char* line_text;
static void print_link_back(const uint8_t *data, size_t size, uint32_t errors);

static void print_link_forth(const uint8_t *data, size_t size, uint32_t errors)
{
    printf("0->1: ");
    print_bytes(data, size);
    printf(" ");
    print_errors(errors);
    printf("\n");

    uart_task_start(PLATFORM_UART1, PLATFORM_UART0, (const uint8_t *)(line_text), strlen(line_text), print_link_back);
}

static void print_link_back(const uint8_t *data, size_t size, uint32_t errors)
{
    printf("1->0: ");
    print_bytes(data, size);
    printf(" ");
    print_errors(errors);
    printf("\n");
}

static void cmd_link(const command_t *command)
{
    if(command->argc != 1)
    {
        printf("error: usage link <text>\n");
        return;
    }

    if(strlen(command->argv[0]) > MAX_ECHO_SYMBOLS)
    {
        printf("error: text longer than %u\n", (unsigned)MAX_ECHO_SYMBOLS);
        return;
    }

    line_text = (char *)(command->argv[0]);

    if(!uart_task_start(PLATFORM_UART0, PLATFORM_UART1, (const uint8_t *)(line_text), strlen(line_text), print_link_forth))
    {
        printf("error: uart is busy\n");
        return;
    }
}

static bool parse_i32(const char *text, int32_t *value)
{
    if (text[0] == '\0' || !(isdigit((unsigned char)text[0]) ||
                             text[0] == '-' || text[0] == '+'))
        return false;

    char *end;
    errno = 0;
    long number = strtol(text, &end, 10);

    if (*end != '\0' || errno == ERANGE ||
        number < INT32_MIN || number > INT32_MAX)
        return false;

    *value = (int32_t)number;
    return true;
}


static void cmd_baud_shift(const command_t *command)
{
    int32_t value;

    if (command->argc != 1 || !parse_i32(command->argv[0], &value))
    {
        printf("error: usage baud_shift <percent>\n");
        return;
    }

    if((value < -50) || (value > 50))
    {
        printf("error: percent must be -50..50\n");
        return;
    }

    printf("baud_shift: uart1 %u baud\n", (unsigned)platform_uart_baud_set(PLATFORM_UART1, 115200*(100+value)/100));
}

static void print_text(const uint8_t *data, size_t size, uint32_t errors)
{
    printf("text: %u chars ", (unsigned)size);
    print_bytes(data, size);
    printf(" ");
    print_errors(errors);
    printf("\n");
}

static void cmd_text(const command_t *command)
{
    if(!uart_task_start(PLATFORM_UART1, PLATFORM_UART0, (const uint8_t *)(text_line), strlen(text_line), print_text))
    {
        printf("error: uart is busy\n");
        return;
    }
}

static void cmd_parity(const command_t *command)
{
    if((command->argc != 2) || ((strcmp(command->argv[0], "none") != 0 && strcmp(command->argv[0], "even") != 0 && strcmp(command->argv[0], "odd") != 0)) || 
            ((strcmp(command->argv[1], "none") != 0 && strcmp(command->argv[1], "even") != 0 && strcmp(command->argv[1], "odd") != 0)))
    {
        printf("error: usage parity none|even|odd none|even|odd\n");
        return;
    }

    platform_parity_t parity0 = PLATFORM_PARITY_NONE;
    platform_parity_t parity1 = PLATFORM_PARITY_NONE;

    if(strcmp(command->argv[0], "even") == 0)
        parity0 = PLATFORM_PARITY_EVEN;
    if(strcmp(command->argv[0], "odd") == 0)
        parity0 = PLATFORM_PARITY_ODD;

    if(strcmp(command->argv[1], "even") == 0)
        parity1 = PLATFORM_PARITY_EVEN;
    if(strcmp(command->argv[1], "odd") == 0)
        parity1 = PLATFORM_PARITY_ODD;

    platform_uart_parity_set(PLATFORM_UART0, parity0);
    platform_uart_parity_set(PLATFORM_UART1, parity1);

    printf("parity: uart0 %s, uart1 %s\n", command->argv[0], command->argv[1]);
}

static uint8_t block_data[BLOCK_SIZE];
static const char* block_mode;

static void print_block(const uint8_t *data, size_t size, uint32_t errors)
{
    platform_uart_rx_irq_set(false);
    printf("block %s: %u/%u ", block_mode, (unsigned)size, (unsigned)BLOCK_SIZE);

    if((memcmp(data, block_data, size) == 0))
        printf("match, ");
    else
        printf("mismatch, ");

    print_errors(errors);
    printf("\n");
}


static void cmd_block(const command_t *command)
{
    if((command->argc != 1) || ((strcmp(command->argv[0], "irq") != 0 && strcmp(command->argv[0], "poll") != 0)))
    {
        printf("error: usage block irq|poll\n");
        return;
    }

    block_mode = (char *)(command->argv[0]);

    if(strcmp(command->argv[0], "irq") == 0)
        platform_uart_rx_irq_set(true);
    else
        platform_uart_rx_irq_set(false);

    for (uint8_t i = 0; i < BLOCK_SIZE; i++)
        block_data[i] = i;

    if(!uart_task_start(PLATFORM_UART1, PLATFORM_UART0, (const uint8_t *)(block_data), BLOCK_SIZE, print_block))
    {
        platform_uart_rx_irq_set(false);
        printf("error: uart is busy\n");
        return;
    }
}

#define SCOPE_SAMPLES   PLATFORM_BLOCK_MAX
#define SCOPE_BAUD_MIN  9600
#define SCOPE_TEXT_MAX  4

static uint8_t scope_rx_data[SCOPE_TEXT_MAX];
static size_t scope_rx_size;
static uint32_t scope_rx_errors;
static uint32_t scope_baud;

static void print_scope_rx(const uint8_t *data, size_t size, uint32_t errors)
{
    scope_rx_size = size;
    scope_rx_errors = errors;
    if (size > sizeof(scope_rx_data))
        size = sizeof(scope_rx_data);
    memcpy(scope_rx_data, data, size);
}

static void print_scope(const uint16_t *samples, uint32_t count, uint32_t time_us)
{
    platform_uart_baud_set(PLATFORM_UART0, 115200);
    platform_uart_baud_set(PLATFORM_UART1, 115200);

    printf("scope: %u samples, %u Hz, %u baud, uart1 ", (unsigned)count, (unsigned)PLATFORM_SAMPLE_RATE_HZ,
           (unsigned)scope_baud);

    for (size_t i = 0; i < scope_rx_size; i++)
        putchar(scope_rx_data[i]);

    printf(" ");
    print_errors(scope_rx_errors);
    printf("\n");

    for (uint32_t i = 0; i < count; i++)
    {
        printf("%u", (unsigned)samples[i]);
        if ((i + 1) % 16 == 0)
            printf("\n");
        else
            printf(" ");
    }
    if (count % 16 != 0) printf("\n");
    printf("scope: end\n");
}

static void cmd_scope(const command_t *command)
{
    if (command->argc != 2) {
        printf("error: usage scope <baud> <text>\n");
        return;
    }

    uint32_t baud;
    if (!parse_u32(command->argv[0], &baud) || baud < SCOPE_BAUD_MIN || baud > 115200) {
        printf("error: usage scope <baud> <text>\n");
        return;
    }

    scope_baud = baud;

    const char *text = command->argv[1];
    if (strlen(text) == 0 || strlen(text) > SCOPE_TEXT_MAX) {
        printf("error: usage scope <baud> <text>\n");
        return;
    }

    platform_uart_baud_set(PLATFORM_UART0, baud);
    platform_uart_baud_set(PLATFORM_UART1, baud);

    scope_rx_size = 0;
    scope_rx_errors = 0;

    if (!block_task_start(SCOPE_SAMPLES, print_scope))
    {
        platform_uart_baud_set(PLATFORM_UART0, 115200);
        platform_uart_baud_set(PLATFORM_UART1, 115200);
        printf("error: adc busy\n");
        return;
    }

    if (!uart_task_start(PLATFORM_UART0, PLATFORM_UART1, (const uint8_t *)text, strlen(text), print_scope_rx))
    {
        printf("error: uart is busy\n");
        return;
    }
}





