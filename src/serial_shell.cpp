#include "serial_shell.h"
#include <Arduino.h>

void serialShellUpdate(SerialShellCommandHandler handleCommand) {
  static char line[96];
  static size_t length = 0;

  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\r') continue;

    if (ch == '\n') {
      line[length] = '\0';
      bool hadCommand = length > 0;
      if (hadCommand) Serial.println();
      handleCommand(line);
      length = 0;
      if (hadCommand) Serial.print("> ");
    } else if (ch == '\b' || ch == 127) {
      if (length) {
        --length;
        Serial.print("\b \b");
      }
    } else if (length < sizeof(line) - 1) {
      line[length++] = ch;
      Serial.write(ch);
    } else {
      length = 0;
      Serial.println("Command too long; discarded");
    }
  }
}
