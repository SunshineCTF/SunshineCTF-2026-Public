# The intended gopher:// POST pivot requires libcurl to transmit encoded CRLF.
# libcurl 8.22 rejects CRLF in gopher selectors, so this challenge uses an
# Alpine release with a compatible libcurl.
FROM python:3.13.7-alpine3.22

RUN addgroup -S webgroup && adduser -S -G webgroup jorgin

# Runtime deps for the wkhtmltopdf binary copied in below, plus libcurl for
# pycurl (libcurl is what gives us gopher:// support).
# NOTE: the upstream guide lists `libssl1.0` and `ttf-ubuntu-font-family`.
# Neither exists in Alpine 3.22 repos, and including either one
# fails the whole `apk add`. OpenSSL 1.0 is handled by the COPY further down.
RUN apk add --no-cache \
    libstdc++ \
    libx11 \
    libxrender \
    libxext \
    libcurl \
    ca-certificates \
    fontconfig \
    freetype \
    ttf-dejavu \
    ttf-droid \
    ttf-freefont \
    ttf-liberation

WORKDIR /app

COPY web/requirements.txt /app/
# pycurl has no musl wheel, so build it here and drop the toolchain again.
RUN apk add --no-cache --virtual .build-deps build-base curl-dev \
 && pip install --no-cache-dir -r requirements.txt \
 && apk del .build-deps
# A newer libcurl silently removes the intended gopher POST primitive.
RUN python -c 'import pycurl; assert tuple(map(int, pycurl.version_info()[1].split(".")[:3])) < (8, 22, 0), "libcurl rejects CRLF in gopher selectors"'

COPY web/ /app/

RUN chmod +x /app/entrypoint.sh && chown -R jorgin:webgroup /app

# Copy the wkhtmltopdf executable directly from the prebuilt image.
COPY --from=icalialabs/wkhtmltopdf:alpine /bin/wkhtmltopdf /bin/wkhtmltopdf

# Copy the necessary libraries over as well
COPY --from=icalialabs/wkhtmltopdf:alpine /lib/libssl.so.1.0.0 /usr/lib/libssl.so.1.0.0
COPY --from=icalialabs/wkhtmltopdf:alpine /lib/libcrypto.so.1.0.0 /usr/lib/libcrypto.so.1.0.0

# Fail the build here rather than at runtime if the binary can't load.
RUN wkhtmltopdf --version

# The objective. Outside /app so it is never served as a static file.
COPY flag.txt /flag.txt
RUN chmod 0644 /flag.txt

USER jorgin

# 5000 is the public console. 8000 is the archive service and is deliberately
# NOT exposed -- it binds 127.0.0.1 and is reachable only from inside.
EXPOSE 5000

CMD ["/app/entrypoint.sh"]
