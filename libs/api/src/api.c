#include "api/api.h"
#include "api/api-commands.h"

#include <stdio.h>
#include <stdint.h>
#include <string.h>

static void cmd_help()
{
    printf("%-16s %-s\n", "help", "list of commands");
    for (uint32_t i = 0; i < api_command_count; i++)
        printf("%-16s %-s\n", api_commands[i].name, api_commands[i].help);
}

void api_handle(const command_t *command)
{
    if (command->truncated)
    {
        printf("error: command longer than %d characters or %d arguments\n",
            STDIO_TEXT_PROTOCOL_QUOTED_LINE_SIZE - 1, STDIO_TEXT_PROTOCOL_QUOTED_MAX_ARGS);
        return;
    }

    if(strcmp(command->name, "help") == 0)
        {
            cmd_help();
            return;
        }
    else
        for (uint32_t i = 0; i < api_command_count; i++)
            if (strcmp(command->name, api_commands[i].name) == 0)
            {
                if (api_commands[i].callback != NULL)
                    api_commands[i].callback(command);
                return;
            }

    printf("error: unknown command '%s', try help\n", command->name);
}
