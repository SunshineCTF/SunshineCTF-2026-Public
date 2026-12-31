FROM postgres:15

# Create data directory with correct permissions before init
RUN mkdir -p /var/lib/postgresql/data \
    && chown -R postgres:postgres /var/lib/postgresql/data \
    && chmod 700 /var/lib/postgresql/data

# Place flag inside the DB container (the target of RCE)
RUN echo "sun{bl1nd_psqli_2_rc3_p4Nd0FyZt8k2}" > /flag.txt && chmod 0644 /flag.txt

RUN apt update && apt install curl -y

# Switch to non-root user
USER postgres

COPY init /docker-entrypoint-initdb.d
