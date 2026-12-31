#!/bin/sh
set -e

# Player-facing URLs should use the public origin
# so links work in real CTF infra. Configure via docker-compose env vars.
PUBLIC_BASE_URL="${PUBLIC_BASE_URL:-https://localhost}"
PUBLIC_BASE_URL="${PUBLIC_BASE_URL%/}"
MAILHOG_PORT="${MAILHOG_PORT:-8025}"

MAILHOG_PUBLIC_URL="${PUBLIC_BASE_URL}:${MAILHOG_PORT}"

if [ -f /var/www/html/index.html ]; then
  sed -i "s|__MAILHOG_PUBLIC_URL__|$MAILHOG_PUBLIC_URL|g" /var/www/html/index.html
fi

exec apache2-foreground
