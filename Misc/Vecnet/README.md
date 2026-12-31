# VecNet SunshineCTF Box
Run: `docker compose up -d`

Challenge is hosted on localhost:80

Player-facing services are the site (`APACHE_PORT`, default 80), read-only
webmail (`MAILHOG_PORT`, default 8025), and a read-only Chroma facade
(`CHROMA_PORT`, default 8000). MailHog SMTP and raw Chroma are internal only.

Every service has a bounded five-retry failure policy and configurable CPU,
memory, and PID limits. After retries are exhausted, operator intervention is
required to diagnose and restart the service.
The checked-in defaults are a deployment starting point, not measured capacity.

## Remaining deployment work

- Generate a per-team flag and archive if the platform supports isolated instances.
- Load-test the configured resource limits in the production environment.
