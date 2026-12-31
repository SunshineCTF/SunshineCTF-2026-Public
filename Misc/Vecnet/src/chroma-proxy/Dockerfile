FROM php@sha256:7e06895d44c29647db123c1b6410dbd7765ccbdd36054b941325ce59a486397b

RUN a2enmod rewrite && sed -i 's/Listen 80/Listen 8000/' /etc/apache2/ports.conf

WORKDIR /var/www/html
COPY .htaccess index.php ./

EXPOSE 8000
CMD ["apache2-foreground"]
