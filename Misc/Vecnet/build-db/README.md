`/build-db` builds the chroma database. This is here because building the database should not be done at deployment time. Rather, the chroma database folder should be included in `/src` as to drastically reduce deployment time.

Use: `docker compose up`