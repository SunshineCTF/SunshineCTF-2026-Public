FROM mailhog/mailhog@sha256:8d76a3d4ffa32a3661311944007a415332c4bb855657f4f6c57996405c009bea
WORKDIR /opt/mailhog

USER root

# Alpine 3.12 is EOL; point at the archive mirror before installing
RUN echo "https://dl-cdn.alpinelinux.org/alpine/v3.12/main" > /etc/apk/repositories && \
    echo "https://dl-cdn.alpinelinux.org/alpine/v3.12/community" >> /etc/apk/repositories && \
    apk update && \
    apk add --no-cache nginx

COPY --chown=mailhog:mailhog mhsendmail_linux_amd64 ./mhsendmail
RUN chmod +x mhsendmail

COPY --chown=mailhog:mailhog *.eml /var/mail
COPY nginx.conf /etc/nginx/nginx.conf
COPY --chown=mailhog:mailhog entrypoint.sh ./entrypoint.sh
RUN chmod +x entrypoint.sh

RUN mkdir -p /var/lib/nginx/tmp /var/log/nginx && \
    chown -R mailhog:mailhog /var/lib/nginx /var/log/nginx /tmp

USER mailhog

EXPOSE 8025
ENTRYPOINT ["./entrypoint.sh"]