`index.html` contains a `__MAILHOG_PUBLIC_URL__` placeholder that is templated at container start by `entrypoint.sh`
using `PUBLIC_BASE_URL` + `MAILHOG_PORT` from `docker-compose.yml`.

`setup.sh` is invoked at image build time to create a seeded `.git/` history in the web root (intentional for the challenge).
Only the player-facing site files and generated `.git/` history are present in the web root; build scripts and container configuration are not served.
