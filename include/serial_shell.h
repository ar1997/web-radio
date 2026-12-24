#pragma once

using SerialShellCommandHandler = void (*)(char *line);

void serialShellUpdate(SerialShellCommandHandler handleCommand);
