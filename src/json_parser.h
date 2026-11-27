#ifndef JSON_PARSER_H
#define JSON_PARSER_H

#include <stdbool.h>
#include "pump_control.h"

#ifdef __cplusplus
extern "C" {
#endif

#define JSON_CMD_ID_MAX_LENGTH 40

typedef struct {
    pump_cmd_t cmd;
    char id[JSON_CMD_ID_MAX_LENGTH];  /* empty if not given */
} pump_command_t;

/**
 * @brief Parse a command such as {"power":"on","id":"42"}.
 * @return true if "power" was "on" or "off". "id" is filled in whenever
 *         the payload is a JSON object that has a usable one.
 */
bool json_parse_command(const char *payload, pump_command_t *result);

/* The builders return a heap string (or NULL). Release it with json_free(). */
char *json_build_ack(const pump_command_t *command, bool accepted, const char *reason);
char *json_build_status(const pump_status_t *status);
void json_free(char *text);

#ifdef __cplusplus
}
#endif

#endif
