#include <Arduino.h>
#include "pump_control.h"
#include "json_parser.h"
#include "wifi_driver.h"
#include "mqtt_driver.h"

static void handleCommand(const mqtt_command_t &message) {
  pump_command_t command;
  const char *reason = "invalid_command";
  bool accepted = false;

  // The parser says what was asked; pump control decides whether it is allowed
  if (json_parse_command(message.payload, &command)) {
    accepted = pump_control_request(command.cmd, &reason);
  }

  // Every command gets an ack
  char *ack = json_build_ack(&command, accepted, reason);
  if (ack != NULL) {
    Serial.printf("ACK %s\n", ack);
    mqtt_publish(ack_topic, ack, 1, 0);
    json_free(ack);
  }
}

static void reportStatus() {
  bool changed = pump_control_take_status_changed();
  bool reconnected = mqtt_take_connected_event();
  if (!changed && !reconnected) {
    return;
  }

  pump_status_t status;
  pump_control_get_status(&status);

  char *text = json_build_status(&status);
  if (text != NULL) {
    Serial.printf("STATUS %s\n", text);
    // While offline nothing is queued; the current status is sent on reconnect
    if (mqtt_is_connected()) {
      mqtt_publish(status_topic, text, 1, 1);
    }
    json_free(text);
  }
}

void setup() {
  Serial.begin(115200);

  // Pump protection first: it must work without any network
  pump_control_init();

  wifi_init_sta();
  if (build_topics(MQTT_DEVICE_ID)) {
    mqtt_app_start();
  }
}

void loop() {
  pump_control_update();

  mqtt_command_t message;
  while (mqtt_receive_command(&message)) {
    handleCommand(message);
  }

  reportStatus();

  delay(10);
}
