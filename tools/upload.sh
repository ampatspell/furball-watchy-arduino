#!/bin/bash
# Builds, uploads and then shows the serial log (115200 baud) until stopped with Ctrl-C or replaced by the next run.
# Board, options and port come from .vscode/arduino.yaml, like the VS Code extension's Upload. Any arduino-cli
# monitor already holding the port (an earlier run) is stopped first. The VS Code Serial Monitor tab can't be closed
# from here: stop it there first, or the upload fails with "port is busy".
#
# Usage: ./tools/upload.sh            (or the "Upload and monitor" VS Code task)
set -euo pipefail
cd "$(dirname "$0")/.."

CLI="/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli"
BAUD=115200

yaml_value() {
  sed -n "s/^$1:[[:space:]]*//p" .vscode/arduino.yaml | head -1
}
board=$(yaml_value board)
configuration=$(yaml_value configuration)
port=$(yaml_value port)
if [ -z "$board" ] || [ -z "$port" ]; then
  echo "board or port missing in .vscode/arduino.yaml" >&2
  exit 1
fi
fqbn="$board${configuration:+:$configuration}"

if pkill -f "arduino-cli monitor -p $port" 2>/dev/null; then
  echo "Stopped the running monitor on $port"
  sleep 0.5 # let it release the port
fi

"$CLI" compile --upload -p "$port" --fqbn "$fqbn" --build-path build .

echo "--- serial log ($port, $BAUD baud); Ctrl-C to stop ---"
exec "$CLI" monitor -p "$port" -c "baudrate=$BAUD" --quiet
