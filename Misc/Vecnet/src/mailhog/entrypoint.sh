#!/bin/sh
set -e

export MH_UI_BIND_ADDR=127.0.0.1:8080
export MH_API_BIND_ADDR=127.0.0.1:8080
export MH_SMTP_BIND_ADDR=127.0.0.1:1025

rm -f /tmp/ready

MailHog -auth-file=/auth &
MAILHOG_PID=$!

/usr/sbin/nginx -t
/usr/sbin/nginx -g "daemon off;" &
NGINX_PID=$!

sleep 0.5
if ! kill -0 "$NGINX_PID" 2>/dev/null; then
  echo "[!] nginx failed to start" >&2
  exit 1
fi

PUBLIC_BASE_URL="${PUBLIC_BASE_URL:-https://localhost}"
PUBLIC_BASE_URL="${PUBLIC_BASE_URL%/}"
if [ -f /var/mail/mail3.eml ]; then
tmp="$(mktemp)"
sed "s|__PUBLIC_BASE_URL__|$PUBLIC_BASE_URL|g" /var/mail/mail3.eml > "$tmp"
cat "$tmp" > /var/mail/mail3.eml
rm -f "$tmp"
fi

for f in /var/mail/*.eml; do
tries=0
while :; do
if ./mhsendmail < "$f"; then
break
fi
tries=$((tries + 1))
if [ "$tries" -ge 25 ]; then
echo "[!] Failed to send seed email after retries: $f" >&2
exit 1
fi
sleep 0.2
done
done

touch /tmp/ready

shutdown() {
  kill "$MAILHOG_PID" "$NGINX_PID" 2>/dev/null || true
  wait "$MAILHOG_PID" "$NGINX_PID" 2>/dev/null || true
}
trap shutdown INT TERM EXIT

while kill -0 "$MAILHOG_PID" 2>/dev/null && kill -0 "$NGINX_PID" 2>/dev/null; do
  sleep 1
done

echo "[!] MailHog or nginx exited unexpectedly" >&2
exit 1
