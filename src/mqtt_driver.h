#ifndef MQTT_DRIVER_H
#define MQTT_DRIVER_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MQTT_BROKER_URI "mqtt://broker.hivemq.com:1883"
// #define MQTT_BROKER_URI "mqtt://192.168.1.78:1883"

#define MQTT_DEVICE_ID "TW-0001"

// Adding password and username for MQTT authentication
static const char MQTT_USERNAME[] = "roofsafe-backend-adapter"; // Replace with your MQTT username
static const char MQTT_PASSWORD[] = "roofsafe-backend-adapter-dev-password"; // Replace with your MQTT password

#define MQTT_TOPIC_MAX_LEN 128
extern char command_topic[MQTT_TOPIC_MAX_LEN];
extern char ack_topic[MQTT_TOPIC_MAX_LEN];
extern char status_topic[MQTT_TOPIC_MAX_LEN];
extern char online_topic[MQTT_TOPIC_MAX_LEN];

#define MQTT_PAYLOAD_BUFFER_SIZE 256

typedef struct {
    /* Empty if the message was too long to accept */
    char payload[MQTT_PAYLOAD_BUFFER_SIZE];
} mqtt_command_t;

/**
 * @brief Build the topic names for this device. Call before mqtt_app_start().
 */
bool build_topics(const char *device_id);

/**
 * @brief Initialize and start the MQTT client.
 */
void mqtt_app_start(void);

/**
 * @brief Queue a message for publishing.
 * @return MQTT message ID, or -1 if the message could not be queued.
 */
int mqtt_publish(const char *topic, const char *payload, int qos, int retain);

/**
 * @brief Take the next received command, without blocking.
 * @return true if one was copied into command.
 */
bool mqtt_receive_command(mqtt_command_t *command);

bool mqtt_is_connected(void);

/**
 * @brief true once after each (re)connection to the broker.
 */
bool mqtt_take_connected_event(void);

#ifdef __cplusplus
}
#endif

#endif // MQTT_DRIVER_H
