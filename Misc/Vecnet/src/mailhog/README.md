`mail3.eml` contains a `__PUBLIC_BASE_URL__` placeholder that is templated at container start by `entrypoint.sh`
using `PUBLIC_BASE_URL` from `docker-compose.yml`.

SMTP is bound to loopback inside this container and is used only to seed the three challenge messages. The public nginx listener permits read-only HTTP methods.
