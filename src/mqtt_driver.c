#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_system.h"
#include "esp_event.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "mqtt_driver.h"

static const char *TAG = "MQTT_DRIVER";

#define MQTT_COMMAND_QUEUE_LENGTH 8

static QueueHandle_t command_queue;
static esp_mqtt_client_handle_t mqtt_client;
static volatile bool connected;
static volatile bool connected_event;

char command_topic[MQTT_TOPIC_MAX_LEN];
char ack_topic[MQTT_TOPIC_MAX_LEN];
char status_topic[MQTT_TOPIC_MAX_LEN];
char online_topic[MQTT_TOPIC_MAX_LEN];

static bool build_topic(char *topic, const char *device_id, const char *name)
{
    int length = snprintf(topic, MQTT_TOPIC_MAX_LEN, "tubewell/%s/%s", device_id, name);
    return length >= 0 && length < MQTT_TOPIC_MAX_LEN;
}

bool build_topics(const char *device_id)
{
    if (device_id == NULL) {
        ESP_LOGE(TAG, "Device ID is NULL");
        return false;
    }

    if (!build_topic(command_topic, device_id, "cmd") ||
        !build_topic(ack_topic, device_id, "ack") ||
        !build_topic(status_topic, device_id, "status") ||
        !build_topic(online_topic, device_id, "online")) {
        ESP_LOGE(TAG, "Generated MQTT topic exceeds buffer size");
        return false;
    }

    return true;
}

static void handle_data(esp_mqtt_event_handle_t event)
{
    /* Long messages arrive in pieces; only look at the first one */
    if (event->current_data_offset != 0) {
        return;
    }

    /* A retained command is an old one replayed by the broker: never act on it */
    if (event->retain) {
        ESP_LOGW(TAG, "Ignoring retained command");
        return;
    }

    mqtt_command_t command = {0};
    if (event->data_len > 0 && event->data_len == event->total_data_len &&
        event->data_len < (int)sizeof(command.payload)) {
        memcpy(command.payload, event->data, event->data_len);
    } else {
        ESP_LOGW(TAG, "Rejecting command of %d bytes", event->total_data_len);
    }

    ESP_LOGI(TAG, "Command received: %s", command.payload);
    if (xQueueSend(command_queue, &command, 0) != pdTRUE) {
        ESP_LOGE(TAG, "Command queue full, command dropped");
    }
}

/* --- MQTT Event Handler --- */
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    esp_mqtt_event_handle_t event = event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT Connected to Broker!");
        esp_mqtt_client_subscribe(event->client, command_topic, 1);
        mqtt_publish(online_topic, "true", 1, 1);
        connected = true;
        connected_event = true;
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "MQTT Disconnected");
        connected = false;
        break;

    case MQTT_EVENT_DATA:
        handle_data(event);
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "MQTT Event Error");
        break;

    default:
        break;
    }
}

/* --- Start MQTT Client --- */
void mqtt_app_start(void) {
    command_queue = xQueueCreate(MQTT_COMMAND_QUEUE_LENGTH, sizeof(mqtt_command_t));
    if (command_queue == NULL) {
        ESP_LOGE(TAG, "Failed to create command queue");
        return;
    }

    esp_mqtt_client_config_t mqtt_cfg = {
        .uri = MQTT_BROKER_URI, // ESP-IDF v4.4 field names
        .username = MQTT_USERNAME,
        .password = MQTT_PASSWORD,
        /* The broker publishes this if the ESP32 disappears */
        .lwt_topic = online_topic,
        .lwt_msg = "false",
        .lwt_qos = 1,
        .lwt_retain = 1,
        .keepalive = 30,
    };

    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (mqtt_client == NULL) {
        ESP_LOGE(TAG, "Failed to initialize MQTT client");
        return;
    }

    ESP_ERROR_CHECK(esp_mqtt_client_register_event(
        mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(mqtt_client));
}

int mqtt_publish(const char *topic, const char *payload, int qos, int retain) {
    if (mqtt_client == NULL || topic == NULL || payload == NULL ||
        qos < 0 || qos > 2 || (retain != 0 && retain != 1)) {
        ESP_LOGE(TAG, "Invalid MQTT publish arguments or client not started");
        return -1;
    }

    int message_id = esp_mqtt_client_enqueue(
        mqtt_client, topic, payload, 0, qos, retain, true);
    if (message_id < 0) {
        ESP_LOGE(TAG, "Failed to queue MQTT message");
    } else {
        ESP_LOGI(TAG, "Queued MQTT message, ID: %d", message_id);
    }
    return message_id;
}

bool mqtt_receive_command(mqtt_command_t *command) {
    return command_queue != NULL && command != NULL &&
           xQueueReceive(command_queue, command, 0) == pdTRUE;
}

bool mqtt_is_connected(void) {
    return connected;
}

bool mqtt_take_connected_event(void) {
    bool happened = connected_event;
    if (happened) {
        connected_event = false;
    }
    return happened;
}
