#include <string.h>

#include "cJSON.h"
#include "json_parser.h"

bool json_parse_command(const char *payload, pump_command_t *result)
{
    if (payload == NULL || result == NULL) {
        return false;
    }
    result->cmd = PUMP_CMD_INVALID;
    result->id[0] = '\0';

    /* 1. Turn the text into a tree. NULL means it was not valid JSON. */
    cJSON *root = cJSON_Parse(payload);
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }

    /* 2. Look fields up by name, and check the type before reading them. */
    const cJSON *id = cJSON_GetObjectItemCaseSensitive(root, "id");
    if (cJSON_IsString(id) && strlen(id->valuestring) < sizeof(result->id)) {
        strcpy(result->id, id->valuestring);
    }

    /* 3. Convert the text into an enum the rest of the program can use. */
    const cJSON *power = cJSON_GetObjectItemCaseSensitive(root, "power");
    if (cJSON_IsString(power)) {
        if (strcmp(power->valuestring, "on") == 0) {
            result->cmd = PUMP_CMD_ON;
        } else if (strcmp(power->valuestring, "off") == 0) {
            result->cmd = PUMP_CMD_OFF;
        }
    }

    /* 4. Free the tree. id and power are invalid after this line. */
    cJSON_Delete(root);
    return result->cmd != PUMP_CMD_INVALID;
}

static void add_string_or_null(cJSON *object, const char *name, const char *value)
{
    if (value != NULL && value[0] != '\0') {
        cJSON_AddStringToObject(object, name, value);
    } else {
        cJSON_AddNullToObject(object, name);
    }
}

char *json_build_ack(const pump_command_t *command, bool accepted, const char *reason)
{
    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
        return NULL;
    }

    const char *power = command->cmd == PUMP_CMD_ON    ? "on"
                        : command->cmd == PUMP_CMD_OFF ? "off"
                                                       : NULL;
    add_string_or_null(root, "id", command->id);
    add_string_or_null(root, "power", power);
    cJSON_AddBoolToObject(root, "accepted", accepted);
    add_string_or_null(root, "reason", reason);

    char *text = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    return text;
}

char *json_build_status(const pump_status_t *status)
{
    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
        return NULL;
    }

    cJSON_AddBoolToObject(root, "latched", status->latched);

    cJSON *phases = cJSON_AddArrayToObject(root, "phases");
    for (int i = 0; i < BL_PHASE_COUNT; i++) {
        cJSON_AddItemToArray(phases, cJSON_CreateBool(status->phases[i]));
    }

    const char *fault = status->fault == PUMP_FAULT_SET_FAILED     ? "set_failed"
                        : status->fault == PUMP_FAULT_RESET_FAILED ? "reset_failed"
                                                                   : NULL;
    add_string_or_null(root, "reason", status->reason);
    add_string_or_null(root, "fault", fault);
    cJSON_AddBoolToObject(root, "previous_latched", status->previous_latched);

    char *text = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    return text;
}

void json_free(char *text)
{
    cJSON_free(text);
}
