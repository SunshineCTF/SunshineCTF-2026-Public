FROM php@sha256:7e06895d44c29647db123c1b6410dbd7765ccbdd36054b941325ce59a486397b

# install git
RUN apt-get update && apt-get install -y git && rm -rf /var/lib/apt/lists/*

# me being lazy probably
RUN git config --global --add safe.directory /var/www/html

WORKDIR /var/www/html

COPY .gitignore .htaccess index.html fetch.php setup.sh ./
COPY files ./files

RUN sh setup.sh

COPY entrypoint.sh /usr/local/bin/vecnet-entrypoint
RUN chmod +x /usr/local/bin/vecnet-entrypoint && rm -f /var/www/html/setup.sh

ENTRYPOINT ["/usr/local/bin/vecnet-entrypoint"]
