#!/bin/sh
# Start the loopback-only archive service, then the public console.
# If the archive dies, take the container down with it so the failure is loud.
set -e

python3 /app/internal.py &
INTERNAL_PID=$!

term() {
  kill "$INTERNAL_PID" 2>/dev/null || true
  exit 0
}
trap term TERM INT

# Give the archive a moment to bind 127.0.0.1:8000.
i=0
while [ "$i" -lt 30 ]; do
  if python3 -c "import socket,sys; s=socket.socket(); sys.exit(0 if s.connect_ex(('127.0.0.1',8000))==0 else 1)" 2>/dev/null; then
    break
  fi
  i=$((i + 1))
  sleep 0.2
done

python3 /app/app.py &
PUBLIC_PID=$!

# Exit as soon as either process stops.
wait -n "$INTERNAL_PID" "$PUBLIC_PID" 2>/dev/null || wait "$INTERNAL_PID" "$PUBLIC_PID"
